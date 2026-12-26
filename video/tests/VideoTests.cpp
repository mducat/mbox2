#include <mbox/i18n/Translation.h>
#include <mbox/video/VideoRenderer.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <numbers>
#include <set>
#include <string>

using namespace mbox;
using namespace mbox::video;
using Catch::Approx;

namespace
{
    constexpr double kRate = 44100.0;

    /** Notes struck at the given times, dying out. */
    std::vector<float> notes (const std::vector<std::pair<double, double>>& timeAndHz, double seconds, double rate = kRate)
    {
        std::vector<float> out (static_cast<std::size_t> (seconds * rate));
        for (const auto& [start, hz] : timeAndHz)
            for (auto i = static_cast<std::size_t> (start * rate); i < out.size(); ++i)
            {
                const double t = static_cast<double> (i) / rate - start;
                out[i] += static_cast<float> (0.2 * std::exp (-2.0 * t) * std::sin (2.0 * std::numbers::pi * hz * t));
            }
        return out;
    }

    std::vector<std::uint8_t> picture (const Motif& motif, const FeatureTrack& track, double time, int w, int h, Style style = {})
    {
        Canvas canvas (w, h);
        drawFrame (canvas, motif, track, time, style);
        std::vector<std::uint8_t> out (static_cast<std::size_t> (w * h) * 4);
        canvas.toBgra (out.data(), static_cast<std::size_t> (w) * 4);
        return out;
    }

    double brightness (const std::vector<std::uint8_t>& bgra)
    {
        double sum = 0.0;
        for (std::size_t i = 0; i < bgra.size(); i += 4)
            sum += bgra[i] + bgra[i + 1] + bgra[i + 2];
        return sum / static_cast<double> (bgra.size()) * 4.0 / 3.0;
    }
}

TEST_CASE ("Feature track finds the band, the note and the attacks", "[video]")
{
    const auto samples = notes ({ { 0.5, 440.0 }, { 1.25, 440.0 } }, 2.0);
    const auto track = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    REQUIRE_FALSE (track.empty());
    CHECK (track.duration() == Approx (2.0));

    std::vector<float> bands (FeatureTrack::kBands), chroma (12);
    track.bands (0.8, bands);
    const auto loudest = static_cast<int> (std::max_element (bands.begin(), bands.end()) - bands.begin());
    CHECK (loudest == 3 * 24 + 18); // A4: three octaves and nine semitones above C1

    track.chroma (0.8, chroma);
    CHECK (std::max_element (chroma.begin(), chroma.end()) - chroma.begin() == 9);
    CHECK (std::count_if (chroma.begin(), chroma.end(), [] (float v) { return v > 0.3f; }) == 1);

    REQUIRE (track.onsets().size() == 2);
    CHECK (track.onsets()[0].time == Approx (0.5).margin (0.04));
    CHECK (track.onsets()[1].time == Approx (1.25).margin (0.04));

    CHECK (track.at (0.1).level < 0.05f);
    CHECK (track.at (0.6).level > 0.7f);
    CHECK (track.at (-1.0).level == 0.0f);
    CHECK (track.at (99.0).level == 0.0f);
}

TEST_CASE ("Feature track follows the tuning", "[video]")
{
    const auto tuning = theory::Tuning::equal (31);
    const auto samples = notes ({ { 0.0, tuning.frequencyOf (5 * 31 + 11) } }, 1.0);
    const auto track = FeatureTrack::analyse (samples, kRate, tuning);
    std::vector<float> chroma (31);
    track.chroma (0.5, chroma);
    CHECK (std::max_element (chroma.begin(), chroma.end()) - chroma.begin() == 11);
}

TEST_CASE ("Feature track finds the chords", "[video]")
{
    // C major as an arpeggio, a silence, then A minor over A.
    std::vector<std::pair<double, double>> score;
    for (int i = 0; i < 9; ++i)
        score.push_back ({ 0.25 * i, std::array { 261.63, 329.63, 392.0 }[static_cast<std::size_t> (i % 3)] });
    auto samples = notes (score, 2.4);
    samples.resize (static_cast<std::size_t> (3.4 * kRate));
    const auto second = notes ({ { 0.0, 110.0 }, { 0.0, 261.63 }, { 0.0, 329.63 }, { 0.0, 440.0 } }, 2.0);
    samples.insert (samples.end(), second.begin(), second.end());

    const auto track = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    REQUIRE (track.chords().size() == 2);
    CHECK (track.chords()[0].steps == std::vector<int> { 0, 4, 7 });
    CHECK (track.chords()[0].root == 0);
    CHECK (track.chords()[0].end == Approx (2.4).margin (0.25));
    CHECK (track.chords()[1].steps == std::vector<int> { 0, 4, 9 });
    CHECK (track.chords()[1].root == 9);
    CHECK (track.chords()[1].start == Approx (3.4).margin (0.15));

    // C E G to A C E: only G moves, up a tone.
    CHECK (track.chords()[0].moves.empty());
    std::vector<float> moved (12);
    for (const auto& m : track.chords()[1].moves)
        moved[static_cast<std::size_t> (track.chords()[0].steps[static_cast<std::size_t> (m.from)])] = m.cents;
    CHECK (track.chords()[1].moves.size() == 3);
    CHECK (moved[0] == 0.0f);
    CHECK (moved[4] == 0.0f);
    CHECK (moved[7] == Approx (200.0f));
    CHECK (track.chords()[1].heights == std::vector<float> { 0.0f, 400.0f, 900.0f });

    for (const auto* id : { "chords", "fractal", "voices", "glides", "braid" })
    {
        const auto& motif = *findMotif (id);
        Style plain;
        plain.names = false;
        CHECK (picture (motif, track, 2.0, 160, 160) != picture (motif, track, 2.0, 160, 160, plain));
    }
}

TEST_CASE ("Feature track: silence, nothing, high rates, cancelling", "[video]")
{
    const auto tuning = theory::Tuning::equal (12);
    CHECK (FeatureTrack::analyse ({}, kRate, tuning).empty());

    const std::vector<float> silence (static_cast<std::size_t> (kRate), 0.0f);
    const auto quiet = FeatureTrack::analyse (silence, kRate, tuning);
    REQUIRE_FALSE (quiet.empty());
    CHECK (quiet.onsets().empty());
    CHECK (quiet.at (0.5).level == 0.0f);

    const auto fast = FeatureTrack::analyse (notes ({ { 0.0, 440.0 } }, 1.0, 96000.0), 96000.0, tuning);
    CHECK (fast.duration() == Approx (1.0).margin (0.001));

    CHECK (FeatureTrack::analyse (silence, kRate, tuning, [] (float) { return false; }).empty());
}

TEST_CASE ("Canvas shapes cover the right area", "[video]")
{
    auto light = [] (Canvas& c)
    {
        double sum = 0.0;
        for (int y = 0; y < c.height(); ++y)
            for (int x = 0; x < c.width(); ++x)
                sum += c.row (y)[x * 3];
        return sum;
    };
    const Colour white { 1.0f, 1.0f, 1.0f };
    {
        Canvas c (100, 100);
        c.disc ({ 50.3f, 49.6f }, 20.0f, white);
        CHECK (light (c) == Approx (std::numbers::pi * 400.0).epsilon (0.02));
    }
    {
        Canvas c (100, 100);
        c.ring ({ 50.0f, 50.0f }, 30.0f, 4.0f, white);
        CHECK (light (c) == Approx (2.0 * std::numbers::pi * 30.0 * 4.0).epsilon (0.02));
    }
    {
        Canvas c (100, 100);
        const std::vector<Point> triangle { { 10.0f, 10.0f }, { 90.0f, 20.0f }, { 30.0f, 80.0f } };
        c.fill (triangle, white);
        CHECK (light (c) == Approx (2700.0).epsilon (0.01));
    }
    {
        // The joints of a polyline are not lit twice.
        Canvas c (100, 100);
        const std::vector<Point> zigzag { { 10.0f, 50.0f }, { 50.0f, 20.0f }, { 60.0f, 80.0f }, { 90.0f, 40.0f } };
        c.polyline (zigzag, 6.0f, { 0.5f, 0.5f, 0.5f });
        float highest = 0.0f;
        for (int y = 0; y < 100; ++y)
            for (int x = 0; x < 100; ++x)
                highest = std::max (highest, c.row (y)[x * 3]);
        CHECK (highest <= 0.501f);
    }
    {
        // Far outside, or not a number: nothing, and no crash.
        Canvas c (40, 30);
        c.disc ({ -500.0f, 1.0e7f }, 20.0f, white);
        c.line ({ std::nanf (""), 0.0f }, { 10.0f, 10.0f }, 2.0f, white);
        c.fill (std::vector<Point> { { -50.0f, -50.0f }, { -10.0f, -50.0f }, { -20.0f, 200.0f } }, white);
        CHECK (light (c) == 0.0);
    }
}

TEST_CASE ("NV12 of grey, black and red", "[video]")
{
    Canvas c (4, 2);
    std::vector<std::uint8_t> out (12);
    c.toNv12 (out.data());
    CHECK (out[0] == 16);
    CHECK (out[8] == 128);
    c.clear ({ 1.0f, 0.0f, 0.0f });
    c.toNv12 (out.data());
    CHECK (std::abs (out[0] - 63) <= 1);
    CHECK (std::abs (out[8] - 102) <= 1);
    CHECK (std::abs (out[9] - 240) <= 1);
}

TEST_CASE ("Every motif draws, reacts to the sound and is a function of time", "[video]")
{
    const auto samples = notes ({ { 0.2, 130.8 }, { 0.2, 261.6 }, { 0.2, 329.6 }, { 0.2, 392.0 }, { 1.2, 220.0 }, { 1.2, 440.0 }, { 1.2, 523.3 } }, 2.5);
    const std::vector<theory::Tuning> tunings { theory::Tuning::equal (12), theory::Tuning::equal (19), theory::Tuning::equal (31), theory::Tuning::equal (128),
                                                theory::Tuning::equal (5), theory::Tuning::equal (13, 1902.0),
                                                theory::Tuning::fromCents ("juste", { 0.0, 203.9, 386.3, 498.0, 702.0, 884.4, 1088.3 }) };
    for (const auto& tuning : tunings)
    {
        const auto track = FeatureTrack::analyse (samples, kRate, tuning);
        for (const auto& motif : allMotifs())
        {
            INFO (motif.id << " in " << tuning.name());
            const auto sounding = picture (motif, track, 0.6, 160, 90);
            CHECK (brightness (sounding) > 5.0);
            CHECK (brightness (sounding) > brightness (picture (motif, track, -5.0, 160, 90)));
            CHECK (sounding != picture (motif, track, 1.5, 160, 90));
            CHECK (sounding == picture (motif, track, 0.6, 160, 90));
            CHECK (brightness (picture (motif, track, 0.6, 90, 160)) > 5.0); // upright
        }
    }
}

TEST_CASE ("The motifs of the frequencies ignore the tuning", "[video]")
{
    const auto samples = notes ({ { 0.2, 110.0 }, { 0.2, 440.0 }, { 0.7, 1760.0 } }, 1.5);
    const auto twelve = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    const auto other = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (31));
    for (const auto* id : { "bars", "sparks", "lava", "planet", "city", "knot", "galaxy",
                            "attractor", "tornado", "ripples", "hyperspace", "morph", "supernova" })
    {
        INFO (id);
        const auto* motif = findMotif (id);
        REQUIRE (motif != nullptr);
        CHECK (picture (*motif, twelve, 0.8, 160, 90) == picture (*motif, other, 0.8, 160, 90));

        // Without movement the picture still follows the sound, at both ends of the reaction.
        for (const float reaction : { 0.0f, 1.0f })
        {
            Style still;
            still.speed = 0.0f;
            still.reaction = reaction;
            CHECK (picture (*motif, twelve, 0.8, 160, 90, still) != picture (*motif, twelve, 0.4, 160, 90, still));
        }
    }
}

TEST_CASE ("Motif identifiers are unique", "[video]")
{
    for (const auto& m : allMotifs())
        CHECK (findMotif (m.id) == &m);
    CHECK (findMotif ("?") == nullptr);
}

TEST_CASE ("Parameters are well formed", "[video]")
{
    const auto check = [] (const std::vector<Parameter>& parameters)
    {
        std::set<std::string> ids { "id" }; // taken: names the motif in a saved project
        for (const auto& p : parameters)
        {
            INFO (p.id);
            CHECK (ids.insert (p.id).second);
            CHECK (p.low < p.high);
            CHECK (p.usual >= p.low);
            CHECK (p.usual <= p.high);
            if (p.whole)
                CHECK (p.usual == std::round (p.usual));
            if (! p.choices.empty())
            {
                CHECK (p.whole);
                CHECK (static_cast<float> (p.choices.size()) == p.high - p.low + 1.0f);
            }
        }
    };
    for (const auto& m : allMotifs())
    {
        INFO (m.id);
        CHECK (m.parameters.size() >= 3);
        check (m.parameters);
    }
    check (effectParameters());

    const std::vector<Parameter> two { { "a", "", "", 0.0f, 1.0f, 0.25f }, { "b", "", "", 1.0f, 9.0f, 3.0f, true } };
    CHECK (completed (two, {}) == Values { 0.25f, 3.0f });
    CHECK (completed (two, { 7.0f, 4.4f, 5.0f }) == Values { 1.0f, 4.0f });
    CHECK (completed (two, { std::nanf (""), -2.0f }) == Values { 0.25f, 1.0f });
}

TEST_CASE ("Every parameter of every motif changes the picture", "[video][parameters]")
{
    // Seven chords, the last one of eight notes: enough for the longest trails and the largest sets of notes.
    std::vector<std::pair<double, double>> played;
    for (int chord = 0; chord < 7; ++chord)
        for (const int step : { 0, 4, 7 })
            played.push_back ({ 0.1 + 0.8 * chord, 220.0 * std::exp2 ((step + 5 * chord % 12) / 12.0) });
    for (const int step : { -21, 2, 9, 11, 14, 18, 37 })
        played.push_back ({ 4.9, 220.0 * std::exp2 (step / 12.0) });
    const auto samples = notes (played, 5.6);
    const auto track = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    REQUIRE (track.chords().size() >= 6);
    for (const auto& motif : allMotifs())
    {
        const auto usual = picture (motif, track, 5.2, 160, 90);
        Style same;
        same.own = completed (motif.parameters, {});
        CHECK (picture (motif, track, 5.2, 160, 90, same) == usual);
        for (std::size_t i = 0; i < motif.parameters.size(); ++i)
        {
            const auto& p = motif.parameters[i];
            for (const float value : { p.low, p.high })
            {
                INFO (motif.id << ", " << p.id << " = " << value);
                auto style = same;
                style.own[i] = value;
                const auto changed = picture (motif, track, 5.2, 160, 90, style);
                CHECK (brightness (changed) > 3.0);
                CHECK ((changed == usual) == (value == p.usual));
            }
        }
        // All of them at one end: nothing divides by zero or runs away.
        for (const bool high : { false, true })
        {
            auto style = same;
            for (std::size_t i = 0; i < motif.parameters.size(); ++i)
                style.own[i] = high ? motif.parameters[i].high : motif.parameters[i].low;
            INFO (motif.id << (high ? ", all high" : ", all low"));
            CHECK (picture (motif, track, 5.2, 160, 90, style) == picture (motif, track, 5.2, 160, 90, style));
        }
    }
}

TEST_CASE ("Effects change the finished picture and nothing else", "[video][effects]")
{
    const auto samples = notes ({ { 0.2, 98.0 }, { 0.2, 261.6 }, { 0.2, 329.6 }, { 0.2, 392.0 } }, 1.5);
    const auto track = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    const auto& motif = *findMotif ("bars");
    const auto& parameters = effectParameters();
    const double attack = 0.24;
    const auto usual = picture (motif, track, attack, 160, 90);

    Style style;
    style.effects = completed (parameters, {});
    CHECK (picture (motif, track, attack, 160, 90, style) == usual);
    CHECK (effectPresets().front().values == style.effects);

    for (std::size_t i = 0; i < parameters.size(); ++i)
        for (const float value : { parameters[i].low, parameters[i].high })
        {
            INFO (parameters[i].id << " = " << value);
            style.effects = completed (parameters, {});
            style.effects[i] = value;
            const auto changed = picture (motif, track, attack, 160, 90, style);
            CHECK ((changed == usual) == (value == parameters[i].usual));
            CHECK (changed == picture (motif, track, attack, 160, 90, style));
            CHECK (brightness (picture (motif, track, attack, 90, 160, style)) > 1.0); // upright
        }
    for (const auto& preset : effectPresets())
    {
        INFO (preset.name);
        style.effects = preset.values;
        CHECK (preset.values.size() == parameters.size());
        CHECK (brightness (picture (motif, track, attack, 160, 90, style)) > 3.0);
        CHECK (picture (motif, track, -5.0, 7, 3, style) == picture (motif, track, -5.0, 7, 3, style)); // tiny, before the sound
    }
}

TEST_CASE ("The motifs and the effects are translated", "[video][i18n]")
{
    const auto check = [] (const char* french)
    {
        INFO (french);
        for (const auto language : i18n::kLanguages)
            CHECK (i18n::hasTranslation (language, french));
    };
    const auto checkAll = [&] (const std::vector<Parameter>& parameters)
    {
        for (const auto& p : parameters)
        {
            check (p.name);
            check (p.tip);
            for (const auto* choice : p.choices)
                check (choice);
        }
    };
    for (const auto& motif : allMotifs())
    {
        check (motif.name);
        check (motif.description);
        checkAll (motif.parameters);
    }
    checkAll (effectParameters());
    for (const auto& preset : effectPresets())
        check (preset.name);
}

TEST_CASE ("Soundtrack conversion", "[video]")
{
    const auto kept = Soundtrack::fromFloat ({ { 0.0f, 1.0f, -2.0f }, { 0.5f, 0.5f, 0.5f } }, 44100.0);
    CHECK (kept.channels == 2);
    CHECK (kept.samples == std::vector<std::int16_t> { 0, 16384, 32767, 16384, -32767, 16384 });
    CHECK (Soundtrack::fromFloat ({ std::vector<float> (9600) }, 96000.0).numFrames() == 4800);
    CHECK (Soundtrack::fromFloat ({}, 44100.0).empty());
}

// Goes through the real encoder: Media Foundation on Windows, ffmpeg elsewhere.
TEST_CASE ("Renders a playable MP4", "[video][encoder]")
{
    const auto file = std::filesystem::temp_directory_path() / u8"mbox_essai_vidéo.mp4";
    std::filesystem::remove (file);

    std::string error;
    {
        const auto trial = file.parent_path() / "mbox_essai_encodeur.mp4";
        const bool available = Mp4Writer::open (trial, { 320, 180, 30 }, {}, error) != nullptr;
        std::error_code ignored;
        std::filesystem::remove (trial, ignored);
        if (! available)
            SKIP ("no encoder on this machine: " << error);
    }

    const auto samples = notes ({ { 0.0, 261.6 }, { 0.5, 329.6 }, { 1.0, 392.0 } }, 2.0);
    const auto track = FeatureTrack::analyse (samples, kRate, theory::Tuning::equal (12));
    RenderRequest request;
    request.motif = findMotif ("halo");
    // 1080 is not a multiple of 16, unlike most sizes that work by luck.
    request.format = { 1920, 1080, 30 };

    SECTION ("whole recording")
    {
        float last = 0.0f;
        const auto result = renderVideo (request, track, { samples, samples }, kRate, file, [&] (float p) { last = p; return true; });
        INFO (result.error);
        REQUIRE (result.ok);
        CHECK (result.frames == 60);
        CHECK (last == 1.0f);

        std::ifstream in (file, std::ios::binary);
        const std::string bytes { std::istreambuf_iterator<char> (in), {} };
        CHECK (bytes.size() > 10000);
        CHECK (bytes.substr (4, 4) == "ftyp");
        CHECK (bytes.find ("avc1") != std::string::npos);
        CHECK (bytes.find ("mp4a") != std::string::npos);
    }
    SECTION ("cancelled: no file left")
    {
        const auto result = renderVideo (request, track, { samples }, kRate, file, [] (float p) { return p < 0.3f; });
        CHECK (result.cancelled);
        CHECK_FALSE (result.ok);
        CHECK_FALSE (std::filesystem::exists (file));
        auto partial = file;
        CHECK_FALSE (std::filesystem::exists (partial.replace_extension (".partiel.mp4")));
    }
    std::error_code ignored;
    std::filesystem::remove (file, ignored);
}
