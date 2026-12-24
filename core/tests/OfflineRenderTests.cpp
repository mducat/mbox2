#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/sound/OfflineRender.h"
#include "mbox/theory/Tuning.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace mbox::sound;
using Catch::Approx;

namespace
{
    constexpr double kRate = 44100.0;

    NoteEvent note (double hz, double start, double length, Instrument instrument = Instrument::piano, float velocity = 0.8f)
    {
        NoteEvent e;
        e.frequencyHz = hz;
        e.instrument = instrument;
        e.velocity = velocity;
        e.startSample = std::llround (start * kRate);
        e.lengthSamples = std::llround (length * kRate);
        return e;
    }

    float peak (const std::vector<float>& x, std::size_t from = 0, std::size_t to = static_cast<std::size_t> (-1))
    {
        float p = 0.0f;
        for (std::size_t i = from; i < std::min (to, x.size()); ++i)
            p = std::max (p, std::abs (x[i]));
        return p;
    }

    /** Strength of the partial at `hz` over one second (Hann window: resolves about 2 Hz). */
    double strength (const std::vector<float>& x, double hz)
    {
        const auto n = std::min (x.size(), static_cast<std::size_t> (kRate));
        double re = 0.0, im = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n));
            const double ph = 2.0 * std::numbers::pi * hz * static_cast<double> (i) / kRate;
            re += w * x[i] * std::cos (ph);
            im += w * x[i] * std::sin (ph);
        }
        return std::hypot (re, im);
    }
} // namespace

TEST_CASE ("Offline render: same samples as the live voice pool", "[sound][offline]")
{
    const std::vector<NoteEvent> events { note (220.0, 0.0, 0.3), note (330.0, 0.1, 0.4, Instrument::guitar), note (275.0, 0.25, 0.2) };

    const auto pool = std::make_unique<VoicePool>();
    pool->prepare (kRate);
    for (const auto& e : events)
        pool->queue (e);
    std::vector<float> live (static_cast<std::size_t> (kRate), 0.0f);
    pool->render (live.data(), static_cast<int> (live.size()));

    const auto r = renderOffline (events, { .sampleRate = kRate });
    REQUIRE (r.gain == 1.0f);
    REQUIRE (r.samples.size() > live.size() / 2);
    bool same = true;
    for (std::size_t i = 0; i < std::min (live.size(), r.samples.size()); ++i)
        same = same && live[i] == r.samples[i];
    CHECK (same);
}

TEST_CASE ("Offline render: notes start on time, whatever their order, and the end dies out", "[sound][offline]")
{
    const auto r = renderOffline ({ note (440.0, 1.0, 0.5), note (220.0, 0.25, 0.5) }, { .sampleRate = kRate });
    const auto at = [] (double s) { return static_cast<std::size_t> (std::llround (s * kRate)); };
    CHECK (peak (r.samples, 0, at (0.25)) == 0.0f);
    CHECK (peak (r.samples, at (0.25), at (0.30)) > 0.01f);
    CHECK (r.seconds() >= 1.5);
    CHECK (r.seconds() < 4.0); // silence is not kept up to the longest tail
    CHECK (peak (r.samples, r.samples.size() - 100) < 1.0e-3f);
}

TEST_CASE ("Offline render: 31-TET pitches are exact", "[sound][offline]")
{
    const auto tuning = mbox::theory::Tuning::equal (31);
    const int third = 5 * 31 + 9; // neutral third over C4: 348 cents, between Eb and E
    const double hz = tuning.frequencyOf (third);
    for (const auto instrument : { Instrument::piano, Instrument::guitar })
    {
        const auto r = renderOffline ({ note (hz, 0.0, 1.5, instrument) }, { .sampleRate = kRate });
        const double wanted = strength (r.samples, hz);
        const double c4 = tuning.frequencyOf (5 * 31);
        CHECK (wanted > 5.0 * strength (r.samples, c4 * std::exp2 (3.0 / 12.0))); // 12-TET Eb
        CHECK (wanted > 5.0 * strength (r.samples, c4 * std::exp2 (4.0 / 12.0))); // 12-TET E
    }
}

TEST_CASE ("Offline render: a loud mix is turned down, not clipped", "[sound][offline]")
{
    std::vector<NoteEvent> events;
    for (int i = 0; i < 12; ++i)
        events.push_back (note (110.0 * (1 + i % 4), 0.0, 1.0, Instrument::guitar, 1.0f));
    const auto raw = renderOffline (events, { .sampleRate = kRate, .ceiling = 0.0f });
    REQUIRE (peak (raw.samples) > 1.0f);
    const auto r = renderOffline (events, { .sampleRate = kRate });
    CHECK (peak (r.samples) == Approx (0.891f).margin (1.0e-4));
    CHECK (r.gain == Approx (0.891f / peak (raw.samples)));
}

TEST_CASE ("Offline render: more notes than the live queue holds", "[sound][offline]")
{
    std::vector<NoteEvent> events;
    const int count = VoicePool::kMaxPending + 500;
    for (int i = 0; i < count; ++i)
    {
        auto e = note (440.0, i * 0.01, 0.005);
        e.instrument = Instrument::drum;
        e.drum = Drum::closedHat;
        events.push_back (e);
    }
    const auto r = renderOffline (events, { .sampleRate = kRate });
    const auto last = static_cast<std::size_t> (events.back().startSample);
    REQUIRE (r.samples.size() > last);
    CHECK (peak (r.samples, last) > 0.01f);
}

TEST_CASE ("Offline render: long tails are faded out, cancelling and empty input give nothing", "[sound][offline]")
{
    // Length 0 rings on for longer than the tail allowed.
    const auto cut = renderOffline ({ note (55.0, 0.0, 0.0) }, { .sampleRate = kRate, .maxTailSeconds = 1.0 });
    CHECK (cut.samples.size() == static_cast<std::size_t> (kRate));
    CHECK (std::abs (cut.samples.back()) < 1.0e-6f);

    int calls = 0;
    const auto cancelled = renderOffline ({ note (220.0, 0.0, 5.0) }, { .sampleRate = kRate, .onProgress = [&] (float p)
    {
        CHECK (p >= 0.0f);
        CHECK (p <= 1.0f);
        return ++calls < 3;
    } });
    CHECK (cancelled.cancelled);
    CHECK (cancelled.samples.empty());
    CHECK (calls == 3);

    CHECK (renderOffline ({}).samples.empty());
}
