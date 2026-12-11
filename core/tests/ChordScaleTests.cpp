#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/ChordScale.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    std::vector<ChordScaleChoice> analyse (std::vector<Chord> chords, Key home = cMajor,
                                           std::vector<std::vector<PitchClass>> melody = {})
    {
        ChordScaleRequest r;
        r.chords = std::move (chords);
        r.home = home;
        r.melody = std::move (melody);
        return progressionChordScales (r);
    }

    const ScaleType& first (const ChordScaleChoice& c) { return c.scales.front().scale.type(); }

    const ChordScaleNote* noteLabelled (const ChordScale& s, const std::string& label)
    {
        for (const auto& n : s.notes)
            if (n.label == label)
                return &n;
        return nullptr;
    }

    bool offers (const ChordScaleChoice& c, const ScaleType& type)
    {
        return std::any_of (c.scales.begin(), c.scales.end(), [&] (const ChordScale& s) { return &s.scale.type() == &type; });
    }
} // namespace

TEST_CASE ("ii-V-I in C: Dorian, Mixolydian, Ionian", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (2), chords::minor7), Chord (PitchClass (7), chords::dominant7),
                              Chord (PitchClass (0), chords::major7) });
    REQUIRE (r.size() == 3);
    CHECK (&first (r[0]) == &scales::dorian);
    CHECK (&first (r[1]) == &scales::mixolydian);
    CHECK (&first (r[2]) == &scales::major);

    // Every chord tone is in the scale; the scale is rooted on the chord.
    CHECK (r[1].scales.front().scale.tonic() == PitchClass (7));
    CHECK (r[1].scales.front().outsideCount == 0);
    CHECK (r[1].scales.front().source.find ("mode V") == 0);
}

TEST_CASE ("Avoid notes: 4 of Ionian, 11 of Mixolydian, b6 of Aeolian, b2 of Locrian", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (0), chords::major7), Chord (PitchClass (7), chords::dominant7),
                              Chord (PitchClass (9), chords::minor7), Chord (PitchClass (11), chords::halfDiminished7) });

    const auto& ionian = r[0].scales.front();
    REQUIRE (noteLabelled (ionian, "11") != nullptr);
    CHECK (noteLabelled (ionian, "11")->role == ChordScaleRole::Avoid);
    CHECK (noteLabelled (ionian, "9")->role == ChordScaleRole::Tension);
    CHECK (noteLabelled (ionian, "13")->role == ChordScaleRole::Tension);
    CHECK (ionian.avoidLabels() == "11");

    const auto& mixo = r[1].scales.front();
    CHECK (noteLabelled (mixo, "11")->role == ChordScaleRole::Avoid);
    CHECK (noteLabelled (mixo, "b7")->role == ChordScaleRole::ChordTone);

    const auto& aeolian = r[2].scales.front();
    CHECK (&aeolian.scale.type() == &scales::naturalMinor); // vi of C
    CHECK (noteLabelled (aeolian, "b13")->role == ChordScaleRole::Avoid);
    CHECK (noteLabelled (aeolian, "11")->role == ChordScaleRole::Tension);

    const auto& locrian = r[3].scales.front();
    CHECK (&locrian.scale.type() == &scales::locrian);
    CHECK (noteLabelled (locrian, "b9")->role == ChordScaleRole::Avoid);
}

TEST_CASE ("Lydian has no avoid note on a major seventh chord", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (5), chords::major7), Chord (PitchClass (7), chords::dominant7),
                              Chord (PitchClass (0), chords::major) });
    CHECK (&first (r[0]) == &scales::lydian); // IV of C
    CHECK (r[0].scales.front().avoidCount() == 0);
    CHECK (noteLabelled (r[0].scales.front(), "#11") != nullptr);
}

TEST_CASE ("Dominant to a minor chord: Phrygian dominant, b9 and b13 are tensions", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (9), chords::minor), Chord (PitchClass (4), chords::dominant7),
                              Chord (PitchClass (9), chords::minor) }, aMinor);
    CHECK (&first (r[1]) == &scales::phrygianDominant);
    const auto& s = r[1].scales.front();
    CHECK (noteLabelled (s, "b9")->role == ChordScaleRole::Tension);
    CHECK (noteLabelled (s, "b13")->role == ChordScaleRole::Tension);
    CHECK (offers (r[1], scales::altered));
    for (const auto& alt : r[1].scales)
        if (&alt.scale.type() == &scales::altered)
        {
            CHECK (alt.omitsFifth);
            CHECK (alt.avoidCount() == 0);
            CHECK (alt.tensionLabels() == "b9, #9, #11, b13");
        }
    CHECK (r[1].referenceLabel.find ("harmonique") != std::string::npos);
}

TEST_CASE ("Secondary dominant takes the scale of its target", "[chordscale]")
{
    // C A7 Dm G7 C: A7 = V7/ii -> D minor -> A Phrygian dominant.
    const auto r = analyse ({ Chord (PitchClass (0), chords::major), Chord (PitchClass (9), chords::dominant7),
                              Chord (PitchClass (2), chords::minor), Chord (PitchClass (7), chords::dominant7),
                              Chord (PitchClass (0), chords::major) });
    CHECK (&first (r[1]) == &scales::phrygianDominant);
    REQUIRE (r[1].context.target.has_value());
    CHECK (r[1].context.target->root() == PitchClass (2));

    // D7 -> G (V7/V): D Mixolydian, all in G major.
    const auto s = analyse ({ Chord (PitchClass (0), chords::major), Chord (PitchClass (2), chords::dominant7),
                              Chord (PitchClass (7), chords::dominant7), Chord (PitchClass (0), chords::major) });
    CHECK (&first (s[1]) == &scales::mixolydian);
    CHECK (s[1].scales.front().outsideCount == 0);
}

TEST_CASE ("Borrowed chord takes the parallel key", "[chordscale]")
{
    // C Fm C: iv borrowed from C minor -> F Dorian (the mode of C minor on F).
    const auto r = analyse ({ Chord (PitchClass (0), chords::major), Chord (PitchClass (5), chords::minor),
                              Chord (PitchClass (0), chords::major) });
    CHECK (r[1].context.origin == ChordOrigin::Borrowed);
    CHECK (&first (r[1]) == &scales::dorian);
    CHECK (r[1].scales.front().outsideCount == 0);
}

TEST_CASE ("Tritone substitution gets Lydian dominant", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (2), chords::minor7), Chord (PitchClass (1), chords::dominant7),
                              Chord (PitchClass (0), chords::major7) });
    CHECK (&first (r[1]) == &scales::lydianDominant);
}

TEST_CASE ("The melody over the chord rules scales out", "[chordscale]")
{
    // Dm7 with a B in the melody: Dorian holds it, Aeolian (Bb) does not.
    const auto r = analyse ({ Chord (PitchClass (2), chords::minor7), Chord (PitchClass (7), chords::dominant7) }, cMajor,
                            { { PitchClass (11) }, {} });
    const auto& dorian = r[0].scales.front();
    CHECK (&dorian.scale.type() == &scales::dorian);
    CHECK (dorian.melodyMisses == 0);
    for (const auto& s : r[0].scales)
        if (&s.scale.type() == &scales::naturalMinor)
            CHECK (s.melodyMisses == 1);

    // A G# in the melody over G7 pushes the scales that hold it (b9) first.
    const auto t = analyse ({ Chord (PitchClass (7), chords::dominant7), Chord (PitchClass (0), chords::major) }, cMajor,
                            { { PitchClass (8) }, {} });
    CHECK (t[0].scales.front().melodyMisses == 0);
    CHECK (t[0].scales.front().scale.contains (PitchClass (8)));
}

TEST_CASE ("Diminished seventh and augmented chords", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (0), chords::major), Chord (PitchClass (1), chords::diminished7),
                              Chord (PitchClass (2), chords::minor) });
    // Passing C#dim7 -> Dm: the leading-tone chord of D minor.
    CHECK ((&first (r[1]) == &scales::superLocrian || &first (r[1]) == &scales::diminishedWholeHalf));
    CHECK (offers (r[1], scales::diminishedWholeHalf));

    ChordScaleContext ctx;
    ctx.key = cMajor;
    ctx.explained = false;
    const auto aug = chordScales (Chord (PitchClass (0), chords::augmented), ctx);
    REQUIRE (! aug.empty());
    CHECK ((&aug.front().scale.type() == &scales::wholeTone || &aug.front().scale.type() == &scales::lydianAugmented));
    CHECK (std::any_of (aug.begin(), aug.end(), [] (const ChordScale& s) { return &s.scale.type() == &scales::wholeTone; }));
}

TEST_CASE ("Scales are distinct and ranked", "[chordscale]")
{
    const auto r = analyse ({ Chord (PitchClass (7), chords::dominant7), Chord (PitchClass (0), chords::major) });
    const auto& scales = r[0].scales;
    REQUIRE (scales.size() >= 4);
    CHECK (scales.front().score == 1.0);
    for (std::size_t i = 1; i < scales.size(); ++i)
    {
        CHECK (scales[i].score <= scales[i - 1].score);
        for (std::size_t j = 0; j < i; ++j)
            CHECK (! (scales[i].scale.pitchClasses() == scales[j].scale.pitchClasses()));
    }
}

TEST_CASE ("Chord-scales in 19-TET and 31-TET", "[chordscale][microtonal]")
{
    for (const int n : { 19, 31 })
    {
        ChordScaleRequest req;
        req.chords = { Chord (PitchClass (0, 12).convertedTo (n), chords::major7),
                       Chord (PitchClass (2, 12).convertedTo (n), chords::minor7),
                       Chord (PitchClass (7, 12).convertedTo (n), chords::dominant7),
                       Chord (PitchClass (0, 12).convertedTo (n), chords::major7) };
        req.home = cMajor;
        const auto r = progressionChordScales (req);
        REQUIRE (r.size() == 4);
        for (const auto& c : r)
        {
            REQUIRE (! c.scales.empty());
            for (const auto& s : c.scales)
            {
                CHECK (s.scale.divisions() == n);
                // Every chord tone of the chord is in the scale (a dominant may leave its fifth out).
                if (! s.omitsFifth)
                    for (const auto pc : req.chords[static_cast<std::size_t> (&c - r.data())].pitchClasses().toVector())
                        CHECK (s.scale.contains (pc));
            }
        }
        CHECK (&first (r[1]) == &scales::dorian);
        CHECK (&first (r[2]) == &scales::mixolydian);
        CHECK (noteLabelled (r[0].scales.front(), "11")->role == ChordScaleRole::Avoid);
    }
}
