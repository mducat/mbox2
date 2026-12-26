#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    A simplified Schenkerian analysis of a melody over a chord progression.

    Schenker hears a tonal piece as the elaboration of a very simple
    background, the Ursatz: a stepwise descent of the upper voice to the tonic
    (the Urlinie, ^3-^2-^1, ^5-^4-^3-^2-^1 or ^8-...-^1) over an arpeggiation
    of the bass through the dominant (the Bassbrechung, I-V-I). Every other
    note prolongs one of these structural notes: the analysis peels the
    melody in layers.

      - background (Hintergrund): the Urlinie and the Bassbrechung;
      - middleground (Mittelgrund): the structural notes of every harmony
        (chord tones on strong beats), linear progressions (Züge) and the
        initial ascent to the head tone (Anstieg);
      - foreground (Vordergrund): every note, the ornamental ones labelled
        with what they do (passing note, neighbour note, appoggiatura,
        suspension, anticipation, escape tone, consonant skip, repetition).

    This is a mechanical reading, not an analyst's: it chooses the Urlinie
    with a score (chord tones, metric weight, duration, ^2 over the
    dominant, ^1 over the final tonic, same register) and labels ornaments
    from their neighbours. Everything is in note numbers of the key's
    division count, so it works in any N-TET (steps are judged in cents);
    the Urlinie needs a 7-degree key (major, minor, modes...).
*/

/** A note of the melody (or of the bass line) to analyse, in beats from the start of the piece. */
struct ReductionNote
{
    int note = 60;      // note number of the key's tuning (MIDI in 12-TET)
    double start = 0.0; // beats
    double beats = 1.0;
    int chord = -1;     // index of the chord it sounds over; -1: found from the time
};

/** A chord of the progression, in beats from the start of the piece. */
struct ReductionChord
{
    Chord chord;
    std::optional<int> bass; // lowest note (note number), if voiced
    double start = 0.0;
    double beats = 4.0;
};

enum class ReductionLevel
{
    background,   // Ursatz: Urlinie (and Bassbrechung)
    middleground, // structural notes of each harmony
    foreground    // ornaments
};

/** What a note does, from the reduction's point of view. */
enum class NoteRole
{
    urlinie,       // a note of the fundamental line
    structural,    // main chord tone of its harmony (middleground)
    ascent,        // initial ascent (Anstieg) to the head tone
    arpeggiation,  // another chord tone, reached or left by leap (consonant skip)
    repetition,    // the same note again in the same harmony
    passing,       // non-chord tone between two notes, by step in one direction
    neighbour,     // non-chord tone a step away from a note it returns to (or incomplete)
    appoggiatura,  // accented non-chord tone reached by leap, resolving by step
    suspension,    // note held (or repeated) into a new harmony, resolving by step
    anticipation,  // note of the next harmony, sounded early
    escape,        // non-chord tone left by leap in the other direction (échappée)
    other          // non-chord tone that fits none of the above
};

/** Short French label ("np", "br", "app", "ret", "ant", "éch", "arp", "rép"), empty for structural roles. */
const char* noteRoleAbbreviation (NoteRole) noexcept;

/** French name ("note de passage", "broderie"...). */
const char* noteRoleName (NoteRole) noexcept;
/** Its plural for this count (Polish has several): "notes de passage". */
std::string noteRolePluralName (NoteRole, int count);

struct ReducedNote
{
    NoteRole role = NoteRole::structural;
    ReductionLevel level = ReductionLevel::foreground;
    int chord = -1;          // chord it sounds over
    bool chordTone = false;
    int degree = 0;          // scale degree 1..7 (1 = tonic), 0 for a note outside the key
    int urlinieDegree = 0;   // ^n of the Urlinie (3, 2, 1...), 0 if not on it
    int prolongs = -1;       // index of the structural note this one elaborates, -1 if none
};

/** The fundamental line: a stepwise descent from the head tone (Kopfton) to the tonic. */
struct Urlinie
{
    int head = 3;           // ^3, ^5 or ^8
    std::vector<int> notes; // melody indices, from the head tone down (head, ..., ^1 or ^2)

    /** The line stops on ^2 over the dominant (an interruption, Unterbrechung: 3-2 ||). */
    bool interrupted = false;
};

/** The bass arpeggiation through the dominant: I - V - I. */
struct Bassbrechung
{
    int openingTonic = -1;  // chord indices, -1 if missing
    int dominant = -1;
    int closingTonic = -1;
    int predominant = -1;   // IV or ii before the dominant (middleground), -1 if none

    bool complete() const noexcept { return openingTonic >= 0 && dominant >= 0 && closingTonic >= 0; }
};

/** A linear progression (Zug): a stepwise line filling the space between two structural notes. */
struct LinearProgression
{
    std::vector<int> notes;  // melody indices, in order
    int span = 3;            // 3 = third (Terzzug), 4 = fourth, 5 = fifth...
    bool descending = true;
};

/** "Terzzug", "Quartzug", "Quintzug", "Sextzug", "Septzug", "Oktavzug". */
const char* linearProgressionName (int span) noexcept;

struct SchenkerAnalysis
{
    std::vector<ReducedNote> notes; // one per melody note
    std::optional<Urlinie> urlinie;
    std::vector<int> ascent;        // melody indices of the initial ascent (Anstieg), up to the head tone (excluded)
    Bassbrechung bass;
    std::vector<int> bassNotes;     // for the Bassbrechung chords (opening, dominant, closing): index into the bass line, -1 if none
    std::vector<LinearProgression> progressions;

    /** Urlinie down to ^1 over the Bassbrechung, ^2 over its dominant and ^1 over its final tonic. */
    bool ursatzComplete = false;

    /** Remarks on the result, in French ("La mélodie ne finit pas sur la tonique..."). */
    std::vector<std::string> remarks;
};

/**
    Analyses `melody` (monophonic, sorted by start) over `chords` in `key`.
    `bassLine`, when given, is the real bass (a bass line written over the
    chords): the Bassbrechung chords are then mapped to its notes.
*/
SchenkerAnalysis analyseSchenker (const std::vector<ReductionNote>& melody,
                                  const std::vector<ReductionChord>& chords,
                                  const Scale& key,
                                  const std::vector<ReductionNote>& bassLine = {});

} // namespace mbox::theory
