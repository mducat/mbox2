#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Modes.h"
#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/Scale.h"

#include <algorithm>
#include <set>
#include <string>

using namespace mbox::theory;

TEST_CASE ("Scale pitch classes")
{
    const Scale cMajor (PitchClass (0), scales::major);
    CHECK (cMajor.pitchClasses() == PitchClassSet ({ 0, 2, 4, 5, 7, 9, 11 }));
    CHECK (cMajor.name() == "C Major");

    // A natural minor is the relative minor of C major
    const Scale aMinor (PitchClass (9), scales::naturalMinor);
    CHECK (aMinor.pitchClasses() == cMajor.pitchClasses());

    // D Dorian too
    CHECK (Scale (PitchClass (2), scales::dorian).pitchClasses() == cMajor.pitchClasses());
}

TEST_CASE ("Scale degrees wrap")
{
    const Scale gMajor (PitchClass (7), scales::major);
    CHECK (gMajor.degree (0).value() == 7);
    CHECK (gMajor.degree (6).value() == 6);   // F#
    CHECK (gMajor.degree (7).value() == 7);   // wraps to tonic
    CHECK (gMajor.degree (-1).value() == 6);
}

TEST_CASE ("Scale quantize snaps to nearest note")
{
    const Scale cMajor (PitchClass (0), scales::major);
    CHECK (cMajor.quantize (60) == 60);  // C stays
    CHECK (cMajor.quantize (61) == 60);  // C# -> C (tie resolves down)
    CHECK (cMajor.quantize (66) == 65);  // F# -> F

    const Scale cPenta (PitchClass (0), scales::majorPentatonic);
    CHECK (cPenta.quantize (65) == 64);  // F -> E
    CHECK (cPenta.quantize (71) == 72);  // B -> C
}

TEST_CASE ("All scale types are well-formed")
{
    for (const auto* t : scales::all())
    {
        REQUIRE_FALSE (t->intervals.empty());
        CHECK (t->intervals.front() == 0);
        for (std::size_t i = 1; i < t->intervals.size(); ++i)
            CHECK (t->intervals[i] > t->intervals[i - 1]);
        CHECK (t->intervals.back() < t->divisions);
        CHECK_FALSE (t->label.empty());
        CHECK (scales::familyOf (*t) != nullptr);
        CHECK (scales::findByName (t->name) == t);
    }

    // Names are the ids saved with projects: they must be unique.
    std::set<std::string_view> names;
    for (const auto* t : scales::all())
        CHECK (names.insert (t->name).second);
}

TEST_CASE ("Scales offered in each tuning")
{
    auto offered = [] (const ScaleType& t, int n)
    {
        const auto list = scales::availableIn (n);
        return std::find (list.begin(), list.end(), &t) != list.end();
    };

    // 12-TET scales everywhere, native microtonal scales only where they sound as designed.
    for (const int n : { 12, 19, 31 })
        CHECK (offered (scales::dorian, n));
    CHECK_FALSE (offered (scales::kleismic19, 12));
    CHECK (offered (scales::kleismic19, 19));
    CHECK_FALSE (offered (scales::kleismic19, 31));
    CHECK_FALSE (offered (scales::mohajira31, 12));
    CHECK_FALSE (offered (scales::mohajira31, 19));
    CHECK (offered (scales::mohajira31, 31));

    // Maqamat: quarter tones are native in 24, well approximated in 31 and 17, not in 19 or 12.
    CHECK (offered (scales::rast, 24));
    CHECK (offered (scales::rast, 31));
    CHECK (offered (scales::rast, 17));
    CHECK_FALSE (offered (scales::rast, 19));
    CHECK_FALSE (offered (scales::rast, 12));

    CHECK (Scale (PitchClass (0, 31), scales::rast).steps() == std::vector<int> { 0, 5, 9, 13, 18, 23, 27 });
}

TEST_CASE ("Mode degree labels")
{
    auto labels = [] (const Scale& s)
    {
        std::vector<std::string> out;
        for (const auto& d : modes::degrees (s))
            out.push_back (d.label);
        return out;
    };

    using L = std::vector<std::string>;
    CHECK (labels (Scale (PitchClass (2), scales::dorian)) == L { "1", "2", "b3", "4", "5", "6", "b7" });
    CHECK (labels (Scale (PitchClass (0), scales::lydian)) == L { "1", "2", "3", "#4", "5", "6", "7" });
    CHECK (labels (Scale (PitchClass (0), scales::altered)) == L { "1", "b2", "b3", "b4", "b5", "b6", "b7" });
    CHECK (labels (Scale (PitchClass (0), scales::superLocrian))[6] == "bb7");

    // Not heptatonic: nearest chromatic interval.
    CHECK (labels (Scale (PitchClass (0), scales::blues)) == L { "1", "b3", "4", "#4", "5", "b7" });

    // Quarter tones read as half accidentals: neutral third and seventh of rast.
    CHECK (labels (Scale (PitchClass (0, 24), scales::rast)) == L { "1", "2", "\xC2\xBD" "b3", "4", "5", "6", "\xC2\xBD" "b7" });

    // 19- and 31-TET are read on their own chain of fifths: their major scale has no accidentals.
    // A 7-note scale that is not read on 7 letters (kleismic) is labelled note by note.
    CHECK (labels (Scale (PitchClass (0, 19), scales::major)) == L { "1", "2", "3", "4", "5", "6", "7" });
    CHECK (labels (Scale (PitchClass (0, 19), scales::kleismic19)) == L { "1", "#1", "b3", "3", "b5", "5", "#6" });
    CHECK (modes::intervalLabel (5, 19) == "b3");
    CHECK (modes::intervalLabel (7, 31) == "#2");          // 7/6, the augmented second of 31-TET
    CHECK (modes::intervalLabel (9, 31) == "\xC2\xBD" "b3"); // neutral third
    CHECK (modes::intervalLabel (25, 31) == "#6");         // 7/4, the augmented sixth
}

TEST_CASE ("Characteristic notes of the modes")
{
    using V = std::vector<int>;
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::dorian)) == V { 5 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::lydian)) == V { 3 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::mixolydian)) == V { 6 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::phrygian)) == V { 1 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::locrian)) == V { 1, 4 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::harmonicMinor)) == V { 6 });
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::major)).empty());
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0), scales::blues)).empty());
    CHECK (modes::characteristicDegrees (Scale (PitchClass (0, 19), scales::kleismic19)).empty()); // too far from both
}

TEST_CASE ("Modes of a scale")
{
    const auto majorModes = modes::modesOf (scales::major, 12);
    REQUIRE (majorModes.size() == 7);
    std::vector<const ScaleType*> types;
    for (const auto& m : majorModes)
        types.push_back (m.type);
    CHECK (types == std::vector<const ScaleType*> { &scales::major, &scales::dorian, &scales::phrygian, &scales::lydian,
                                                     &scales::mixolydian, &scales::naturalMinor, &scales::locrian });

    // Brightness: Lydian > Ionian > Mixolydian > Dorian > Aeolian > Phrygian > Locrian.
    auto b = [&] (int r) { return majorModes[static_cast<std::size_t> (r)].brightness; };
    CHECK (b (3) > b (0));
    CHECK (b (0) > b (4));
    CHECK (b (4) > b (1));
    CHECK (b (1) > b (5));
    CHECK (b (5) > b (2));
    CHECK (b (2) > b (6));

    // Every melodic minor mode is named, in its own family.
    for (const auto& m : modes::modesOf (scales::melodicMinor, 12))
    {
        REQUIRE (m.type != nullptr);
        CHECK (m.type->family == scales::melodicMinor.family);
    }

    // Symmetric scales have few distinct modes.
    CHECK (modes::modesOf (scales::wholeTone, 12).size() == 1);
    CHECK (modes::modesOf (scales::diminishedHalfWhole, 12).size() == 2);
    CHECK (modes::modesOf (scales::kleismic19, 19).size() == 7);

    // Modes with no name of their own are generated once, with a stable name that can be saved.
    const auto& k3 = scales::modeOf (scales::kleismic19, 2);
    CHECK (&k3 != &scales::kleismic19);
    CHECK (k3.divisions == 19);
    CHECK (std::vector<int> (k3.intervals.begin(), k3.intervals.end()) == std::vector<int> { 0, 1, 5, 6, 10, 14, 15 });
    CHECK (scales::findByName (k3.name) == &k3);
    CHECK (&scales::modeOf (scales::kleismic19, 2) == &k3);
    CHECK (&scales::parentOf (k3) == &scales::kleismic19);
    CHECK (&scales::modeOf (k3, 5) == &scales::kleismic19);
    for (const auto& m : modes::modesOf (k3, 19))
        CHECK (m.type != nullptr);

    CHECK (&scales::modeOf (scales::major, 1) == &scales::dorian);
    CHECK (&scales::parentOf (scales::locrian) == &scales::major);
    CHECK (&scales::parentOf (scales::altered) == &scales::melodicMinor);
    CHECK (&scales::parentOf (scales::minorPentatonic) == &scales::majorPentatonic);
}

TEST_CASE ("Chords on the degrees of a mode")
{
    const auto triads = modes::chordsOnDegrees (Scale (PitchClass (2), scales::dorian), 3);
    REQUIRE (triads.size() == 7);
    CHECK (triads[0].symbol == "Dm");
    CHECK (triads[0].numeral == "i");
    CHECK (triads[3].symbol == "G");   // the major IV of Dorian
    CHECK (triads[3].numeral == "IV");
    CHECK (triads[5].numeral == "vi\xC2\xB0");

    const auto sevenths = modes::chordsOnDegrees (Scale (PitchClass (0), scales::major), 4);
    CHECK (sevenths[0].numeral == "IM7");
    CHECK (sevenths[1].numeral == "ii7");
    CHECK (sevenths[4].symbol == "G7");
    CHECK (sevenths[6].numeral == "vii\xC3\xB8" "7");

    // In 31-TET the neutral-third scale gives chords no 12-TET name covers, still named.
    const auto neutral = modes::chordsOnDegrees (Scale (PitchClass (0, 31), scales::mohajira31), 3);
    REQUIRE (neutral.size() == 7);
    CHECK_FALSE (neutral[0].symbol.empty());

    // Chords without a usual name are written as their notes.
    const auto kleismic = modes::chordsOnDegrees (Scale (PitchClass (0, 19), scales::kleismic19), 3);
    CHECK (kleismic[0].symbol == "C Eb Gb");

    CHECK (modes::chordsOnDegrees (Scale (PitchClass (0), scales::blues)).empty());
}

TEST_CASE ("Step patterns")
{
    CHECK (modes::stepPattern (Scale (PitchClass (0), scales::major)) == std::vector<int> { 2, 2, 1, 2, 2, 2, 1 });
    CHECK (modes::stepPattern (Scale (PitchClass (0, 19), scales::major)) == std::vector<int> { 3, 3, 2, 3, 3, 3, 2 });
    CHECK (modes::stepPattern (Scale (PitchClass (0, 19), scales::negri19)) == std::vector<int> { 3, 2, 2, 2, 2, 2, 2, 2, 2 });
}

TEST_CASE ("Scale note names on the chain of fifths")
{
    using S = std::vector<std::string>;
    ScopedNoteNaming english (NoteNaming::English);

    CHECK (modes::noteNames (Scale (PitchClass (2), scales::dorian)) == S { "D", "E", "F", "G", "A", "B", "C" });
    CHECK (modes::noteNames (Scale (PitchClass (6), scales::major)) == S { "F#", "G#", "A#", "B", "C#", "D#", "E#" });
    CHECK (modes::noteNames (Scale (PitchClass (1), scales::major)) == S { "Db", "Eb", "F", "Gb", "Ab", "Bb", "C" });

    // 19-TET: C# (1 step) and Db (2 steps) are different notes.
    CHECK (modes::noteName (PitchClass (1, 19)) == "C#");
    CHECK (modes::noteName (PitchClass (2, 19)) == "Db");
    CHECK (modes::noteNames (Scale (PitchClass (0, 19), scales::naturalMinor)) == S { "C", "D", "Eb", "F", "G", "Ab", "Bb" });

    // 31-TET: half sharps / flats (diesis), e.g. the neutral third of rast on C.
    CHECK (modes::noteNames (Scale (PitchClass (0, 31), scales::rast))[2] == "E\xC2\xBD" "b");
    CHECK (modes::noteName (PitchClass (1, 31)) == "C\xC2\xBD" "#");

    // 24-TET quarter tones.
    CHECK (modes::noteName (PitchClass (1, 24)) == "C\xC2\xBD" "#");
}
