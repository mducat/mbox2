#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Scala.h"

#include <cmath>

using namespace mbox::theory;
using Catch::Approx;

namespace
{
    // 5-limit just intonation, as found in the Scala archive (comments, mixed notations, trailing text).
    constexpr const char* kJust = "! ji_12.scl\n"
                                  "!\n"
                                  "5-limit just intonation\n"
                                  " 12\n"
                                  "!\n"
                                  " 16/15\n"
                                  " 9/8   whole tone\n"
                                  " 6/5\n"
                                  " 5/4\n"
                                  " 4/3\n"
                                  " 45/32\n"
                                  " 3/2\n"
                                  " 8/5\n"
                                  " 5/3\n"
                                  " 9/5\n"
                                  " 15/8\n"
                                  " 2/1\n";

    double c4 (const Tuning& t) { return t.frequencyOf (t.middleC()); }
} // namespace

TEST_CASE ("Scala: parsing a .scl file")
{
    std::string error;
    const auto scl = scala::parseScl (kJust, &error);
    REQUIRE (scl.has_value());
    CHECK (error.empty());
    CHECK (scl->description == "5-limit just intonation");
    CHECK (scl->size() == 12);
    CHECK (scl->pitchText[1] == "9/8");
    CHECK (scl->cents[6] == Approx (701.955).margin (1e-3));
    CHECK (scl->cents.back() == Approx (1200.0));

    // Cents, whole numbers, CRLF line ends, empty description
    const auto mixed = scala::parseScl ("!\r\n\r\n 3\r\n 400.0\r\n 701.955 fifth\r\n 2\r\n");
    REQUIRE (mixed.has_value());
    CHECK (mixed->description.empty());
    CHECK (mixed->cents == std::vector<double> { 400.0, 701.955, 1200.0 });
}

TEST_CASE ("Scala: invalid .scl files are refused with a reason")
{
    std::string error;
    CHECK_FALSE (scala::parseScl ("", &error));
    CHECK_FALSE (error.empty());

    CHECK_FALSE (scala::parseScl ("desc\n 3\n 9/8\n 5/4\n", &error)); // one pitch missing
    CHECK (error.find ("3 notes") != std::string::npos);

    CHECK_FALSE (scala::parseScl ("desc\n 2\n 9/8\n deux\n", &error));
    CHECK_FALSE (scala::parseScl ("desc\n 2\n -3/2\n 2/1\n", &error));
    CHECK_FALSE (scala::parseScl ("desc\n 0\n", &error));
    CHECK_FALSE (scala::parseScl ("desc\n 200\n", &error));
    CHECK_FALSE (scala::parseScl ("desc\n 1\n -1200.0\n", &error)); // period below 1/1
}

TEST_CASE ("Scala: a scale becomes a table tuning, 1/1 on middle C")
{
    const auto imported = scala::toTuning (*scala::parseScl (kJust));
    const auto& t = imported.tuning;
    CHECK (imported.warnings.empty());
    CHECK (t.name() == "5-limit just intonation");
    CHECK_FALSE (t.isEqual());
    CHECK (t.divisions() == 12);
    CHECK (t.periodCents() == Approx (1200.0));
    CHECK (t.stepCents (4) == Approx (386.3137).margin (1e-3));

    // Without a .kbm: middle C at its 12-TET pitch (A4 = 440 Hz), the scale built on it.
    CHECK (c4 (t) == Approx (261.6256).epsilon (1e-6));
    CHECK (t.frequencyOf (60 + 7) == Approx (c4 (t) * 1.5));
    CHECK (t.frequencyOf (60 + 12 + 4) == Approx (c4 (t) * 2.5));

    CHECK (scala::toTuning (*scala::parseScl (kJust), nullptr, "JI").tuning.name() == "JI");
}

TEST_CASE ("Scala: non-octave scales and unsorted degrees")
{
    // Bohlen-Pierce (13 equal steps of the tritave 3/1)
    std::string bp = "Bohlen-Pierce\n 13\n";
    for (int i = 1; i <= 12; ++i)
        bp += " " + std::to_string (1901.955 * i / 13) + "\n";
    bp += " 3/1\n";
    const auto t = scala::toTuning (*scala::parseScl (bp)).tuning;
    CHECK (t.divisions() == 13);
    CHECK (t.periodCents() == Approx (1901.955).margin (1e-3));
    CHECK (t.frequencyOf (t.middleC() + 13) == Approx (c4 (t) * 3.0));
    CHECK_FALSE (t.isEqual()); // only octave divisions become N-TET
    CHECK (t.name() == "Bohlen-Pierce");

    const auto messy = scala::toTuning (*scala::parseScl ("messy\n 4\n 5/4\n 9/8\n 3\n 2/1\n"));
    CHECK (messy.warnings.size() == 2); // 3/1 folded into the octave, then sorted
    CHECK (messy.tuning.stepCents (1) == Approx (203.91).margin (0.01));
    CHECK (messy.tuning.stepCents (2) == Approx (386.31).margin (0.01));
    CHECK (messy.tuning.stepCents (3) == Approx (701.955).margin (0.01));
}

TEST_CASE ("Scala: keyboard mappings place the scale in pitch")
{
    const auto scl = *scala::parseScl (kJust);

    SECTION ("linear mapping, A4 = 440 Hz on the scale's major sixth")
    {
        const auto kbm = scala::parseKbm ("! A440.kbm\n0\n0\n127\n60\n69\n440.0\n12\n! Mapping.\n");
        REQUIRE (kbm.has_value());
        CHECK (kbm->isLinear());
        const auto imported = scala::toTuning (scl, &*kbm);
        CHECK (imported.warnings.empty());
        CHECK (c4 (imported.tuning) == Approx (264.0)); // 440 * 3/5
        CHECK (imported.tuning.frequencyOf (69) == Approx (440.0));
    }

    SECTION ("reference frequency on degree 0, scale starting on another key")
    {
        // Degree 0 on MIDI 62 at 300 Hz: it becomes the tuning's C4.
        const auto kbm = scala::parseKbm ("0\n0\n127\n62\n62\n300\n0\n");
        REQUIRE (kbm.has_value());
        CHECK (c4 (scala::toTuning (scl, &*kbm).tuning) == Approx (300.0));

        // Same on MIDI 74 at 600 Hz: brought down an octave next to middle C.
        const auto high = scala::parseKbm ("0\n0\n127\n74\n74\n600\n0\n");
        CHECK (c4 (scala::toTuning (scl, &*high).tuning) == Approx (300.0));
    }

    SECTION ("non-linear mapping: white keys play a 7-note scale")
    {
        const auto major = *scala::parseScl ("JI major\n 7\n 9/8\n 5/4\n 4/3\n 3/2\n 5/3\n 15/8\n 2/1\n");
        const auto kbm = scala::parseKbm ("12\n0\n127\n60\n69\n440\n7\n0\nx\n1\nx\n2\n3\nx\n4\nx\n5\nx\n6\n");
        REQUIRE (kbm.has_value());
        CHECK_FALSE (kbm->isLinear());
        CHECK (kbm->mapping[1] == -1);
        CHECK (kbm->mapping[9] == 5);
        const auto imported = scala::toTuning (major, &*kbm);
        CHECK (imported.warnings.size() == 1);
        CHECK (c4 (imported.tuning) == Approx (264.0)); // key 69 is degree 5 = 5/3
    }

    SECTION ("invalid .kbm files")
    {
        std::string error;
        CHECK_FALSE (scala::parseKbm ("0\n0\n127\n60\n", &error));
        CHECK_FALSE (error.empty());
        CHECK_FALSE (scala::parseKbm ("0\n0\n127\n60\n200\n440\n0\n", &error));
        CHECK_FALSE (scala::parseKbm ("0\n0\n127\n60\n69\n-440\n0\n", &error));
        CHECK_FALSE (scala::parseKbm ("2\n0\n127\n60\n69\n440\n12\n0\nquoi\n", &error));
    }
}

TEST_CASE ("Scala: exporting writes files that read back to the same tuning")
{
    SECTION ("equal temperament, in cents, octave as 2/1")
    {
        const auto t = Tuning::equal (19).withConcertA (432.0);
        const auto text = scala::writeScl (t);
        CHECK (text.find ("\n 19\n") != std::string::npos);
        CHECK (text.find (" 63.157895\n") != std::string::npos);
        CHECK (text.find (" 2/1\n") != std::string::npos);

        const auto scl = scala::parseScl (text);
        const auto kbm = scala::parseKbm (scala::writeKbm (t));
        REQUIRE (scl.has_value());
        REQUIRE (kbm.has_value());
        CHECK (scl->description == "19-TET");
        const auto back = scala::toTuning (*scl, &*kbm).tuning;
        CHECK (back.divisions() == 19);
        CHECK (back.isEqual()); // keeps the 19-TET note names
        CHECK (back.concertA() == Approx (432.0));
        for (const int note : { 0, 50, 95, 109, 127, 200 })
            CHECK (back.frequencyOf (note) == Approx (t.frequencyOf (note)).epsilon (1e-8));
    }

    SECTION ("just intervals are written as ratios")
    {
        const auto t = scala::toTuning (*scala::parseScl (kJust)).tuning;
        const auto text = scala::writeScl (t, "JI");
        CHECK (text.find ("\nJI\n") != std::string::npos);
        for (const char* r : { " 16/15\n", " 9/8\n", " 45/32\n", " 3/2\n", " 15/8\n", " 2/1\n" })
            CHECK (text.find (r) != std::string::npos);

        // Also after the 6-decimal round trip of the saved project state
        std::vector<double> rounded;
        for (int i = 0; i < t.divisions(); ++i)
            rounded.push_back (std::round (t.stepCents (i) * 1e6) / 1e6);
        CHECK (scala::writeScl (Tuning::fromCents ("JI", rounded)).find (" 45/32\n") != std::string::npos);

        // An irrational table (1/4-comma meantone fifth) stays in cents
        const auto meantone = Tuning::fromCents ("mean", { 0.0, 696.578 });
        CHECK (scala::writeScl (meantone).find (" 696.578\n") != std::string::npos);
    }
}
