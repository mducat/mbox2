#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    Voice-leading rules of classical four-part writing that checkVoiceLeading()
    looks for. "Error" rules are the classic forbidden progressions; "warning"
    rules are things usually avoided but sometimes accepted.
*/
enum class VoiceLeadingRule
{
    parallelFifths,        // two voices move in the same direction from a perfect fifth to another
    parallelOctaves,       // same with octaves / unisons
    contraryFifths,        // fifth to fifth by contrary motion
    contraryOctaves,       // octave to octave by contrary motion
    hiddenFifths,          // outer voices reach a fifth by similar motion, soprano leaping
    hiddenOctaves,         // same with an octave
    voiceOverlap,          // a voice goes past the previous note of a neighbouring voice
    unresolvedLeadingTone, // the leading tone of a dominant does not rise to the tonic
    doubledLeadingTone,    // the leading tone appears twice in a dominant chord
    unresolvedSeventh,     // the seventh of a chord does not fall by step
    wideSpacing,           // more than an octave between two adjacent upper voices
    largeLeap,             // a voice leaps more than an octave
    melodicTritone,        // a voice leaps a tritone
};

enum class VoiceLeadingSeverity
{
    error,
    warning,
};

/** One chord of the passage to check: its notes and, when known, the chord they spell. */
struct VoicedChord
{
    std::vector<int> notes;       // note numbers (MIDI in 12-TET, octave * N + step in N-TET); sorted internally
    std::optional<Chord> chord;   // root + quality; identified from the notes when missing
};

/**
    A problem found by checkVoiceLeading(). Voices are numbered from the bass
    (0) up, in the chord `chord`; for a transition (`transition` true) the
    problem lies between chord `chord` and chord `chord + 1`, and the voices
    have the same indices in both chords.
*/
struct VoiceLeadingIssue
{
    VoiceLeadingRule rule;
    VoiceLeadingSeverity severity;
    int chord = 0;
    bool transition = true;
    std::vector<int> voices;  // involved voices (usually two, one for a single-voice problem)
    std::string title;        // "Quintes parallèles"
    std::string detail;       // "alto / soprano : Do4-Sol4 → Ré4-La4"
    std::string explanation;  // why it is a problem and how to fix it (French, for the UI)
};

/** Short French name of a rule ("Quintes parallèles"). */
std::string_view voiceLeadingRuleName (VoiceLeadingRule rule) noexcept;

/**
    Checks the voice leading of a chord sequence in an N-division octave and
    returns the issues found, ordered by chord.

    Voices are the notes of each chord from low to high. When two consecutive
    chords have the same number of notes, every voice is followed (all pairs of
    voices are checked for parallels, plus overlaps and leaps); when the counts
    differ, only the outer voices (bass and soprano) are compared, and the
    leading tone / seventh are followed to the closest note.

    Since each chord is given as a set of notes, a voice crossing can't be told
    apart from the voices swapping parts: crossings show up as overlaps
    (chevauchements).

    Intervals are measured in steps of the tuning: the perfect fifth is
    edo::fifth (divisions), so 11 steps of 19-TET or 18 of 31-TET. With `key`
    (major or minor), the dominant chord of the key is recognised even before
    a deceptive cadence; dominants are also recognised by their resolution a
    fifth down (secondary dominants included).
*/
std::vector<VoiceLeadingIssue> checkVoiceLeading (const std::vector<VoicedChord>& chords, int divisions,
                                                  const std::optional<Scale>& key = std::nullopt);

/** French name of voice `index` among `count` voices: "basse", "ténor", "alto", "soprano"... */
std::string voiceName (int index, int count);

} // namespace mbox::theory
