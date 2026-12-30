#pragma once

#include "mbox/theory/Accompaniment.h"
#include "mbox/theory/Chord.h"
#include "mbox/theory/Form.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Spelling.h"
#include "mbox/theory/Tuning.h"

#include <string>
#include <vector>

namespace mbox::notation
{

/** One chord of the piece. Durations are in ticks (theory::kTicksPerQuarter per quarter note). */
struct MusicXmlChord
{
    theory::Chord chord;     // root + quality, in the tuning's divisions
    std::vector<int> notes;  // voicing: note numbers of the tuning, ascending (empty: a rest on the chord staves)
    std::string symbol;      // chord symbol as shown ("Bb7sus4", "C6/9", "Dm9/F"); empty = built from the chord and its bass
    std::string roman;       // degree in the key ("V7/V"), written as a lyric under the chord staves (may be empty)
    int ticks = 48;          // duration (> 0)
    theory::ChordGesture gesture = theory::ChordGesture::together; // written as an arpeggio sign or a tremolo
};

/** One note of the melody or of the bass line, timed from the start of its chord (like the composition's written notes). */
struct MusicXmlLineNote
{
    int note = 60;           // note number of the tuning
    int chordIndex = 0;
    int start = 0;           // ticks from the start of the chord
    int length = 12;         // ticks
    bool tie = false;        // tied to the next note of the line (same pitch, starting where this one ends)
    bool chordTone = true;   // false: passing / neighbour note, spelled towards the next note (C# up to D, Eb down to D)
};

/** A new tempo from a chord on. */
struct MusicXmlTempo
{
    int chordIndex = 0;
    double tempoBpm = 120.0; // like MusicXmlScore::tempoBpm
};

struct MusicXmlScore
{
    std::string title = "Composition";
    double tempoBpm = 120.0;                // beats of the meter per minute (dotted quarters in 6/8, halves in 2/2)
    std::vector<MusicXmlTempo> tempoChanges; // after the start
    theory::TimeSignature meter;            // 4/4 if not valid
    theory::SpelledKey key = theory::SpelledKey::fromPitchClass (theory::PitchClass (0), false);
    theory::Tuning tuning;                  // tuning of every note number above (12-TET: MIDI notes)
    std::vector<MusicXmlChord> chords;
    std::vector<MusicXmlLineNote> melody;   // treble staff above the chords (left out when empty)
    std::vector<MusicXmlLineNote> bass;     // bass staff under the chords (left out when empty)
    std::vector<theory::FormSection> sections; // rehearsal marks, double bars, repeat signs

    /**
        How notes off the 12-TET grid are written (see writeMusicXml):
        false (default): the closest 12-TET note (or quarter tone), the cents left under the line notes;
        true: the exact pitch as a decimal <alter> (Dorico, Finale; MuseScore drops such alterations).
    */
    bool exactAlter = false;
};

struct MusicXmlInfo
{
    int measures = 0;
    int parts = 0;
    bool microtonal = false; // some note is off the 12-TET grid (see MusicXmlScore::exactAlter)
};

/**
    The piece as a MusicXML 4.0 score (score-partwise, uncompressed .musicxml),
    for MuseScore, Dorico, Finale, Sibelius...

    Parts, top to bottom: "Mélodie" (treble clef, when there is a melody),
    "Accords" (piano grand staff: the voicings, notes below middle C on the
    bass staff, roman numerals as lyrics) and "Basse" (bass clef, when there
    is a bass line). Chord symbols (<harmony>), the tempo and the section
    marks go on the top part.

    Durations: 12 divisions per quarter note, so triplets are exact. Every
    sound is cut at the bar lines and written with tied values the way the
    composition engraves it (theory::splitDuration); gaps in the lines are
    rests, empty bars whole-bar rests, the last bar is completed with rests.

    Spelling: chord tones as in the chord (Db7: Cb, not B), other notes by
    their degree in the key. In another tuning than 12-TET each note is
    spelled from the closest 12-TET note (19-TET E = E, 21 cents low).
    By default the notation stays readable everywhere: a note 40 to 60 cents
    off gets a quarter-tone accidental (<alter> 0.5, which MuseScore reads),
    the others the 12-TET accidental, and the cents left are written under
    the melody and bass notes ("-21", a second lyric line); the tuning's name
    is written at the start. With exactAlter the <alter> carries the exact
    pitch instead (E - 21 cents = -0.211), as the standard allows; MuseScore
    (3 and 4) reads such values as naturals, Dorico and Finale play them.

    Sections: a rehearsal mark at their first chord, a double bar line before
    them when they start on a bar line, repeat signs when they are played more
    than once and both ends fall on bar lines (else "×2" next to the mark).
*/
std::string writeMusicXml (const MusicXmlScore& score, MusicXmlInfo* info = nullptr);

/** Escapes &, <, >, " and ' for XML text and attributes. */
std::string escapeXml (const std::string& text);

} // namespace mbox::notation
