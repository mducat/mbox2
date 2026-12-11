#include <mbox/rhythm/Rhythm.h>
#include <mbox/sound/Instruments.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

using namespace mbox::rhythm;
using Catch::Approx;

TEST_CASE ("Meter grouping and names", "[rhythm]")
{
    CHECK (Meter { 4, 4, {} }.groups() == std::vector<int> { 1, 1, 1, 1 });
    CHECK (Meter { 6, 8, {} }.groups() == std::vector<int> { 3, 3 });
    CHECK (Meter { 12, 8, {} }.groups() == std::vector<int> { 3, 3, 3, 3 });
    CHECK (Meter { 7, 8, {} }.groups() == std::vector<int> { 2, 2, 3 });
    CHECK (Meter { 5, 8, {} }.groups() == std::vector<int> { 2, 3 });
    CHECK (Meter { 7, 8, { 3, 2, 2 } }.groups() == std::vector<int> { 3, 2, 2 });

    CHECK (Meter { 4, 4, {} }.name() == "4/4");
    CHECK (Meter { 6, 8, {} }.name() == "6/8");
    CHECK (Meter { 7, 8, {} }.name() == "7/8 (2+2+3)");

    CHECK (Meter { 4, 4, {} }.defaultSteps() == 16);
    CHECK (Meter { 6, 8, {} }.defaultSteps() == 12);
    CHECK (Meter { 7, 8, {} }.defaultSteps() == 14);
    CHECK (Meter { 7, 8, {} }.quarterNotes() == Approx (3.5));

    const auto m = Meter::parse ("7/8 (3+2+2)");
    REQUIRE (m);
    CHECK (m->numerator == 7);
    CHECK (m->groups() == std::vector<int> { 3, 2, 2 });
    const auto additive = Meter::parse ("3+3+2/8");
    REQUIRE (additive);
    CHECK (additive->numerator == 8);
    CHECK (additive->groups() == std::vector<int> { 3, 3, 2 });
    CHECK_FALSE (Meter::parse ("4/3"));
    CHECK_FALSE (Meter::parse ("7/8 (3+3)"));
}

TEST_CASE ("Metrical weights", "[rhythm]")
{
    const auto w = metricalWeights ({ 4, 4, {} }, 16);
    // downbeat > beat 3 > beats 2, 4 > eighth offbeats > sixteenths
    CHECK (w[0] > w[8]);
    CHECK (w[8] > w[4]);
    CHECK (w[4] == w[12]);
    CHECK (w[4] > w[2]);
    CHECK (w[2] > w[1]);
    CHECK (w[1] == w[3]);

    // 6/8: the second dotted quarter is heavier than the other eighths.
    const auto c = metricalWeights ({ 6, 8, {} }, 12);
    CHECK (c[6] > c[2]);
    CHECK (c[6] > c[4]);
    CHECK (c[0] > c[6]);

    // 7/8 (2+2+3): beats on eighths 0, 2, 4.
    const auto a = metricalWeights ({ 7, 8, {} }, 7);
    CHECK (a[2] > a[1]);
    CHECK (a[4] > a[5]);
    CHECK (a[4] > a[6]);

    // Ternary grid: 12 steps in 4/4 = eighth-note triplets.
    const auto t = metricalWeights ({ 4, 4, {} }, 12);
    CHECK (t[3] > t[1]);
    CHECK (t[1] == t[2]);
}

TEST_CASE ("Euclidean rhythms (Toussaint)", "[rhythm]")
{
    CHECK (toString (euclidean (3, 8)) == "x..x..x.");
    CHECK (toString (euclidean (5, 8)) == "x.xx.xx.");
    CHECK (toString (euclidean (2, 5)) == "x.x..");
    CHECK (toString (euclidean (3, 4)) == "x.xx");
    CHECK (toString (euclidean (4, 9)) == "x.x.x.x..");
    CHECK (toString (euclidean (4, 16)) == "x...x...x...x...");
    CHECK (toString (euclidean (0, 4)) == "....");
    CHECK (toString (euclidean (6, 6)) == "xxxxxx");

    for (int k = 1; k <= 13; ++k)
        CHECK (countOnsets (euclidean (k, 13)) == k);

    // Maximally even: intervals differ by at most one.
    const auto iv = intervals (euclidean (7, 16));
    CHECK (*std::max_element (iv.begin(), iv.end()) - *std::min_element (iv.begin(), iv.end()) <= 1);

    CHECK (toString (euclidean (3, 8, 1)) == ".x..x..x");
    CHECK (euclideanRotation (euclidean (5, 12, 3)) == 3);
    CHECK (euclideanRotation (parsePattern ("x..x..x.")) == 0);
    CHECK_FALSE (euclideanRotation (parsePattern ("xx......")));
}

TEST_CASE ("Pattern helpers", "[rhythm]")
{
    const auto p = parsePattern ("X..x|..x.");
    CHECK (p.size() == 8);
    CHECK (p[0] == Step::accent);
    CHECK (toString (p) == "X..x..x.");
    CHECK (intervalString (p) == "3-3-2");
    CHECK (toString (rotate (p, 3)) == "x..x.X..");
    CHECK (toString (resample (parsePattern ("x..x..x."), 16)) == "x.....x.....x...");
}

TEST_CASE ("Timelines", "[rhythm]")
{
    for (const auto& t : timelines())
        CHECK (static_cast<std::size_t> (t.meter.defaultSteps()) % parsePattern (t.pattern).size() == 0);

    CHECK (recogniseTimeline (parsePattern ("x..x..x...x.x...")) == "Clave son 3-2");
    CHECK (recogniseTimeline (parsePattern ("x.....x.....x...")) == "Tresillo");
    CHECK (recogniseTimeline (parsePattern ("x...x...x...x...")).empty());
    CHECK (euclideanRotation (parsePattern ("x.x.xx.x.x.x"))); // the bembé bell is a rotation of E(7,12)
}

TEST_CASE ("Syncopation (Longuet-Higgins & Lee)", "[rhythm]")
{
    const Meter m { 4, 4, {} };
    CHECK (syncopation (parsePattern ("x...x...x...x..."), m) == 0);
    CHECK (syncopation (parsePattern ("x.......x......."), m) == 0);
    CHECK (syncopation (parsePattern ("x..x..x...x.x..."), m) > 0);
    // Anticipating beat 3 syncopates more than playing on it.
    CHECK (syncopation (parsePattern ("x......x........"), m) > syncopation (parsePattern ("x.......x......."), m));

    const auto straight = parsePattern ("x...x...x...x...");
    const auto pushed = syncopate (straight, m, 1.0);
    CHECK (countOnsets (pushed) == 4);
    CHECK (syncopation (pushed, m) > syncopation (straight, m));
    CHECK (syncopate (straight, m, 0.0) == straight);
    // The heaviest non-downbeat (beat 3) is pushed first.
    CHECK (toString (syncopate (straight, m, 0.34)) == "x...x..x....x...");

    CHECK (toString (offbeats (m, 16)) == "..x...x...x...x.");
    CHECK (toString (offbeats ({ 6, 8, {} }, 12)) == ".x.x.x.x.x.x");
}

TEST_CASE ("Swing", "[rhythm]")
{
    CHECK (applySwing (0.0, SwingUnit::eighth, 2.0 / 3.0) == Approx (0.0));
    CHECK (applySwing (0.5, SwingUnit::eighth, 2.0 / 3.0) == Approx (2.0 / 3.0));
    CHECK (applySwing (1.0, SwingUnit::eighth, 2.0 / 3.0) == Approx (1.0));
    CHECK (applySwing (1.5, SwingUnit::eighth, 0.5) == Approx (1.5));
    CHECK (applySwing (0.25, SwingUnit::sixteenth, 0.75) == Approx (0.375));

    Section s;
    s.swing = 2.0 / 3.0;
    s.swingUnit = SwingUnit::eighth;
    CHECK (stepTime (s, 8, 1) == Approx (2.0 / 3.0));
    CHECK (stepTime (s, 8, 2) == Approx (1.0));
}

TEST_CASE ("Section: hits, solo / mute, meter change, grooves", "[rhythm]")
{
    auto s = defaultSection();
    REQUIRE (s.voices.size() == 4);
    const auto hits = barHits (s);
    CHECK (hits.size() == 2 + 2 + 8 + 5);
    CHECK (std::is_sorted (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.time < b.time; }));
    CHECK (hits.front().time == Approx (0.0));

    s.voices[1].solo = true;
    CHECK (barHits (s).size() == 2);
    s.voices[1].muted = true;
    CHECK_FALSE (s.isAudible (1));
    CHECK_FALSE (s.isAudible (0));

    const auto six = withMeter (defaultSection(), { 6, 8, {} });
    CHECK (six.voices[0].steps() == 12);
    CHECK (six.meter.numerator == 6);

    for (const auto& g : grooves())
    {
        const auto section = fromGroove (g);
        CHECK_FALSE (section.voices.empty());
        for (const auto& v : section.voices)
        {
            CHECK (v.steps() >= Section::kMinSteps);
            CHECK (v.steps() <= Section::kMaxSteps);
            CHECK (countOnsets (v.pattern) > 0);
        }
    }

    // Polyrhythm: 3 against 4 lands together only on the downbeat.
    Section poly;
    poly.voices = { makeVoice (poly.meter, {}, "4"), makeVoice (poly.meter, {}, "3") };
    poly.voices[0].pattern = euclidean (4, 16);
    poly.voices[1].pattern = euclidean (3, 12);
    const auto ph = barHits (poly);
    CHECK (ph.size() == 7);
    CHECK (stepTime (poly, 12, 4) == Approx (4.0 / 3.0));
}

TEST_CASE ("Percussion voices", "[rhythm][sound]")
{
    using namespace mbox::sound;
    for (int d = 0; d < kNumDrums; ++d)
    {
        DrumVoice v;
        v.start (static_cast<Drum> (d), 48000.0, 1.0f, 1234u + static_cast<unsigned> (d));
        double energy = 0.0;
        float peak = 0.0f;
        int n = 0;
        while (v.isActive() && n < 48000 * 4)
        {
            const float x = v.next();
            REQUIRE (std::isfinite (x));
            energy += x * x;
            peak = std::max (peak, std::abs (x));
            ++n;
        }
        INFO (drumName (static_cast<Drum> (d)));
        CHECK (energy > 0.5);
        CHECK (peak < 2.0f);
        CHECK_FALSE (v.isActive()); // dies out by itself
        CHECK (n < 48000 * 3 + 2);
        CHECK (generalMidiNote (static_cast<Drum> (d)) >= 35);
    }

    // Through the pool, scheduled sample-accurately.
    VoicePool pool;
    pool.prepare (48000.0);
    NoteEvent e;
    e.instrument = Instrument::drum;
    e.drum = Drum::clave;
    e.frequencyHz = 0.0;
    e.startSample = 100;
    REQUIRE (pool.queue (e));
    std::vector<float> buf (256, 0.0f);
    pool.render (buf.data(), 256);
    for (int i = 0; i < 100; ++i)
        CHECK (buf[static_cast<std::size_t> (i)] == 0.0f);
    CHECK (pool.numActiveVoices() == 1);
    CHECK (pool.currentSample() == 256);

    // A closed hi-hat chokes the open one.
    VoicePool kit;
    kit.prepare (48000.0);
    e.startSample = 0;
    e.drum = Drum::openHat;
    kit.queue (e);
    kit.render (buf.data(), 256);
    e.drum = Drum::closedHat;
    kit.queue (e);
    for (int k = 0; k < 80; ++k)
        kit.render (buf.data(), 256);
    CHECK (kit.numActiveVoices() == 0);
}
