#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/VoiceLeadingCheck.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Scale cMajor { PitchClass (0), scales::major };

    VoicedChord voiced (std::vector<int> notes, const Chord& chord) { return { std::move (notes), chord }; }
    VoicedChord voiced (std::vector<int> notes) { return { std::move (notes), std::nullopt }; }

    const Chord C  { PitchClass (0), chords::major };
    const Chord Dm { PitchClass (2), chords::minor };
    const Chord F  { PitchClass (5), chords::major };
    const Chord G  { PitchClass (7), chords::major };
    const Chord G7 { PitchClass (7), chords::dominant7 };

    std::vector<VoiceLeadingRule> rulesOf (const std::vector<VoiceLeadingIssue>& issues)
    {
        std::vector<VoiceLeadingRule> rules;
        for (const auto& i : issues)
            rules.push_back (i.rule);
        return rules;
    }

    const VoiceLeadingIssue* find (const std::vector<VoiceLeadingIssue>& issues, VoiceLeadingRule rule)
    {
        const auto it = std::find_if (issues.begin(), issues.end(), [rule] (const auto& i) { return i.rule == rule; });
        return it == issues.end() ? nullptr : &*it;
    }
} // namespace

TEST_CASE ("A textbook I - IV - V - I has no voice-leading fault")
{
    const std::vector<VoicedChord> chords {
        voiced ({ 48, 64, 67, 72 }, C), // C3 E4 G4 C5
        voiced ({ 53, 65, 69, 72 }, F), // F3 F4 A4 C5
        voiced ({ 43, 62, 67, 71 }, G), // G2 D4 G4 B4
        voiced ({ 48, 64, 67, 72 }, C),
    };
    CHECK (checkVoiceLeading (chords, 12, cMajor).empty());

    // Same result when the chords are identified from the notes.
    std::vector<VoicedChord> bare;
    for (const auto& c : chords)
        bare.push_back (voiced (c.notes));
    CHECK (checkVoiceLeading (bare, 12, cMajor).empty());
}

TEST_CASE ("Parallel fifths and octaves are found between the right voices")
{
    // C3 G3 E4 C5 -> D3 A3 F4 D5: bass/tenor in fifths, bass/soprano in octaves.
    const auto issues = checkVoiceLeading ({ voiced ({ 48, 55, 64, 72 }, C), voiced ({ 50, 57, 65, 74 }, Dm) }, 12, cMajor);

    const auto* fifths = find (issues, VoiceLeadingRule::parallelFifths);
    REQUIRE (fifths != nullptr);
    CHECK (fifths->severity == VoiceLeadingSeverity::error);
    CHECK (fifths->chord == 0);
    CHECK (fifths->transition);
    CHECK (fifths->voices == std::vector<int> { 0, 1 });
    CHECK (! fifths->explanation.empty());
    CHECK (fifths->title == "Quintes parallèles");

    const auto* octaves = find (issues, VoiceLeadingRule::parallelOctaves);
    REQUIRE (octaves != nullptr);
    CHECK (octaves->voices == std::vector<int> { 0, 3 });

    // G3-C5 -> A3-D5 is a fourth (+ octave) each time: not a fault.
    const auto rules = rulesOf (issues);
    CHECK (std::count (rules.begin(), rules.end(), VoiceLeadingRule::parallelFifths) == 1);
}

TEST_CASE ("Fifths are measured in the current tuning")
{
    // 19-TET: the fifth is 11 steps. C3 = 4 * 19 = 76, G3 = 87, D3 = 79, A3 = 90.
    const auto issues = checkVoiceLeading ({ voiced ({ 76, 87 }), voiced ({ 79, 90 }) }, 19);
    REQUIRE (issues.size() == 1);
    CHECK (issues.front().rule == VoiceLeadingRule::parallelFifths);

    // The same note numbers in 12-TET are major sevenths, not fifths.
    CHECK (find (checkVoiceLeading ({ voiced ({ 76, 87 }), voiced ({ 79, 90 }) }, 12), VoiceLeadingRule::parallelFifths) == nullptr);
}

TEST_CASE ("Leading tone of the dominant must rise to the tonic in the soprano")
{
    // G2 D4 G4 B4 -> C3 C4 E4 G4: the soprano B4 falls to G4.
    const auto issues = checkVoiceLeading ({ voiced ({ 43, 62, 67, 71 }, G), voiced ({ 48, 60, 64, 67 }, C) }, 12, cMajor);
    REQUIRE (issues.size() == 1);
    CHECK (issues.front().rule == VoiceLeadingRule::unresolvedLeadingTone);
    CHECK (issues.front().severity == VoiceLeadingSeverity::error);
    CHECK (issues.front().voices == std::vector<int> { 3 });
}

TEST_CASE ("An inner leading tone may fall to the fifth of the tonic chord")
{
    // G2 B3 D4 G4 -> C2 G3 E4 E5: the tenor B3 drops to G3 (tolerated).
    CHECK (checkVoiceLeading ({ voiced ({ 43, 59, 62, 67 }, G), voiced ({ 36, 55, 64, 76 }, C) }, 12, cMajor).empty());
}

TEST_CASE ("Seventh of a seventh chord must fall by step")
{
    // G2 B3 F4 G4 -> C2 C4 G4 E5: the alto F4 rises to G4.
    const auto issues = checkVoiceLeading ({ voiced ({ 43, 59, 65, 67 }, G7), voiced ({ 36, 60, 67, 76 }, C) }, 12, cMajor);
    REQUIRE (issues.size() == 1);
    CHECK (issues.front().rule == VoiceLeadingRule::unresolvedSeventh);
    CHECK (issues.front().voices == std::vector<int> { 2 });

    // F4 -> E4 is fine.
    CHECK (checkVoiceLeading ({ voiced ({ 43, 59, 65, 67 }, G7), voiced ({ 36, 60, 64, 76 }, C) }, 12, cMajor).empty());
}

TEST_CASE ("Doubled leading tone is reported once, with its consequence")
{
    // G2 B3 D4 B4 -> C3 C4 E4 C5: B doubled, and both resolve in octaves.
    const auto issues = checkVoiceLeading ({ voiced ({ 43, 59, 62, 71 }, G), voiced ({ 48, 60, 64, 72 }, C) }, 12, cMajor);
    const auto* doubled = find (issues, VoiceLeadingRule::doubledLeadingTone);
    REQUIRE (doubled != nullptr);
    CHECK (! doubled->transition);
    CHECK (doubled->voices == std::vector<int> { 1, 3 });
    CHECK (find (issues, VoiceLeadingRule::parallelOctaves) != nullptr);
}

TEST_CASE ("Overlaps, spacing and leaps are warnings")
{
    // The lower voice rises above the previous note of the upper one.
    const auto overlap = checkVoiceLeading ({ voiced ({ 60, 64 }), voiced ({ 66, 67 }) }, 12);
    REQUIRE (find (overlap, VoiceLeadingRule::voiceOverlap) != nullptr);
    CHECK (find (overlap, VoiceLeadingRule::voiceOverlap)->severity == VoiceLeadingSeverity::warning);

    // More than an octave between alto and soprano.
    const auto spacing = checkVoiceLeading ({ voiced ({ 48, 55, 64, 79 }, C) }, 12);
    REQUIRE (spacing.size() == 1);
    CHECK (spacing.front().rule == VoiceLeadingRule::wideSpacing);
    CHECK (spacing.front().voices == std::vector<int> { 2, 3 });

    const auto leap = checkVoiceLeading ({ voiced ({ 48, 72 }), voiced ({ 48, 86 }) }, 12);
    CHECK (find (leap, VoiceLeadingRule::largeLeap) != nullptr);
}

TEST_CASE ("Voice names follow the number of voices")
{
    CHECK (voiceName (0, 4) == "basse");
    CHECK (voiceName (1, 4) == "ténor");
    CHECK (voiceName (2, 4) == "alto");
    CHECK (voiceName (3, 4) == "soprano");
    CHECK (voiceName (1, 3) == "alto");
    CHECK (voiceName (2, 5) == "voix 3");
}
