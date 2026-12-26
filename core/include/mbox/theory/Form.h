#pragma once

#include "mbox/theory/FunctionalAnalysis.h"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Form of a whole piece: the progression cut into sections (A, B, pont,
    couplet, refrain...), each one possibly repeated, and every section read
    as phrases of 4 or 8 bars with the cadence that ends them.

    A section is a boundary: it starts on chord `first` and runs up to the
    chord before the next section (or to the end). Chords before the first
    section belong to no section.

    The analysis builds on the functional analysis (analyseFunctions): the
    keys of the regions and its cadences. Durations are in beats.
*/

/** One section of the form. */
struct FormSection
{
    std::string label; // "A", "B", "A'", "Pont", "Intro", "Couplet", "Refrain", "Coda"...
    int first = 0;     // first chord
    int repeats = 1;   // times it is played: 2 or more = written between repeat signs

    static constexpr int kMaxRepeats = 8;

    friend bool operator== (const FormSection&, const FormSection&) = default;
};

/** The labels offered for a new section, in the order of a menu. */
const std::vector<std::string>& sectionLabels();

/**
    Cleans a list of sections up: sorted by first chord, one section per
    chord (the last one given wins), first chords inside [0, numChords),
    repeats in [1, kMaxRepeats], empty labels replaced by a letter.
*/
std::vector<FormSection> normaliseSections (std::vector<FormSection> sections, int numChords);

/** Last chord (inclusive) of sections[index], in a normalised list. */
int sectionLast (const std::vector<FormSection>& sections, std::size_t index, int numChords);

/** Index of the section chord `chord` belongs to, -1 for none (before the first section). */
int sectionOf (const std::vector<FormSection>& sections, int chord);

/** A label in the current language: the French ones above ("Couplet") are the ids saved with projects and give the
    colours, so they are translated only when shown. Handles the parts of a project section ("Couplet · A", "Couplet 2"). */
std::string displaySectionLabel (const std::string& label);
/** The other way round, for a label typed by the user: "Verse" -> "Couplet". Other names are unchanged. */
std::string canonicalSectionLabel (const std::string& shown);

/**
    Label for a section started at `chord`: the letter after the ones used
    so far ("A" for the first section, then "B"...).
*/
std::string suggestSectionLabel (const std::vector<FormSection>& sections, int chord);

/**
    The chords in the order they are played, repeats written out: a section
    played twice comes twice in a row. Chords before the first section are
    played once.
*/
std::vector<int> playOrder (const std::vector<FormSection>& sections, int numChords);

/**
    Same sections after the progression changed: `newIndexOfFirst` gives the
    new first chord of each section (for a removed first chord, the chord that
    took its place). Sections that end up on the same chord keep the later
    one (the earlier was emptied); sections past the end disappear.
*/
std::vector<FormSection> remapSections (const std::vector<FormSection>& sections, int newNumChords,
                                        const std::function<int (int)>& newIndexOfFirst);

/** One phrase of a section. */
struct Phrase
{
    int first = 0, last = 0;       // chords, inclusive
    int startBeat = 0, beats = 0;  // from the start of the piece (written once, without repeats)
    double bars = 0.0;             // length in bars (beats / beatsPerBar)

    std::optional<CadenceKind> cadence; // the cadence that ends it (nullopt: none, an open phrase)
    int cadenceChord = -1;

    bool regular = true;           // as long as the phrase length asked for (4 or 8 bars)
    std::string role;              // "antécédent", "conséquent" (in a period), else empty
    std::string description;       // "4 mesures, cadence parfaite"
};

/** One section, analysed. */
struct SectionAnalysis
{
    FormSection section;
    int last = 0;                  // last chord, inclusive
    int beats = 0;
    double bars = 0.0;
    Key startKey, endKey;          // keys of its first and last chords
    std::vector<Phrase> phrases;
    std::optional<CadenceKind> ending; // cadence of its last phrase
    bool closed = false;           // ends with a perfect cadence

    int similarTo = -1;            // earlier section it resembles most (-1: none above 50 %)
    double similarity = 0.0;       // 0..1
    bool transposed = false;       // the resemblance is a transposition

    std::vector<std::string> remarks; // French sentences, for the UI
};

struct FormAnalysis
{
    std::vector<SectionAnalysis> sections; // the sections given (or the whole piece as one, without label)
    std::string sequence;          // labels in playing order, repeats written out: "A A B A"
    std::string name;              // "forme AABA (chanson)", "forme ternaire (ABA)"...
    int totalBars = 0;             // with the repeats, rounded up
    int beatsPerBar = 4;           // units of the durations per bar, as given to analyseForm (ticks per bar when durations are in ticks)
    std::vector<std::string> remarks; // about the whole piece
};

/**
    Analyses the form. `chords` and `beats` give each chord of the
    progression and its duration (in beats, or in any unit: ticks... with
    `beatsPerBar` in the same unit), `functions` its functional analysis (same
    size). `phraseBars` is the expected phrase length (4 or 8 bars).
    With no section, the whole progression is read as one section.
*/
FormAnalysis analyseForm (const std::vector<Chord>& chords, const std::vector<int>& beats,
                          const FunctionalAnalysis& functions, const std::vector<FormSection>& sections,
                          int phraseBars = 4, int beatsPerBar = 4);

/** "Do majeur", "fa# mineur": the key's name in French (note names follow theory::noteNaming). */
std::string frenchKeyName (const Key& key);

} // namespace mbox::theory
