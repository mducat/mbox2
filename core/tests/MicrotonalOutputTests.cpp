#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/midi/MicrotonalOutput.h"

#include <algorithm>
#include <cmath>
#include <set>

using namespace mbox;
using namespace mbox::midi;
using Catch::Approx;

namespace
{
    bool isNoteOn (const Message& m) { return m.size() == 3 && (m[0] & 0xf0) == 0x90 && m[2] > 0; }
    bool isNoteOff (const Message& m) { return m.size() == 3 && (m[0] & 0xf0) == 0x80; }
    bool isBend (const Message& m) { return m.size() == 3 && (m[0] & 0xf0) == 0xe0; }
    int channelOf (const Message& m) { return (m[0] & 0x0f) + 1; }
    int bendOf (const Message& m) { return m[1] | (m[2] << 7); }

    /**
        Plays the messages on an imaginary synth whose channels have a bend
        range, and gives the MIDI pitch of each note-on (key + bend of its channel).
    */
    struct Receiver
    {
        double range = 2.0;
        int bend[17] {};
        double keyPitch[128] {};
        std::vector<double> played;

        Receiver()
        {
            std::fill (std::begin (bend), std::end (bend), 8192);
            for (int k = 0; k < 128; ++k)
                keyPitch[k] = k;
        }

        void feed (const std::vector<Message>& messages)
        {
            for (const auto& m : messages)
            {
                if (isBend (m))
                    bend[channelOf (m)] = bendOf (m);
                else if (isNoteOn (m))
                    played.push_back (keyPitch[m[1]] + (bend[channelOf (m)] - 8192) / 8192.0 * range);
                else if (m.size() > 7 && m[0] == 0xf0 && m[1] == 0x7f && m[3] == 0x08 && m[4] == 0x02)
                    for (int i = 0; i < m[6]; ++i)
                    {
                        const auto* e = &m[7 + 4 * static_cast<std::size_t> (i)];
                        keyPitch[e[0]] = mtsPitch (e[1], e[2], e[3]);
                    }
            }
        }
    };
} // namespace

TEST_CASE ("MIDI pitches of tuning notes", "[midi-out]")
{
    CHECK (midiPitchOfFrequency (440.0) == Approx (69.0));
    CHECK (midiPitchOf (theory::Tuning(), 60) == Approx (60.0));

    // 31-TET: middle C is note 155, one step above is 1200/31 cents higher.
    const auto t31 = theory::Tuning::equal (31);
    CHECK (midiPitchOf (t31, 155) == Approx (60.0));
    CHECK (midiPitchOf (t31, 156) == Approx (60.0 + 12.0 / 31.0));

    // Concert A is honoured: A4 = 432 Hz sounds lower than key 69.
    CHECK (midiPitchOf (theory::Tuning().withConcertA (432.0), 69) == Approx (69.0 + 12.0 * std::log2 (432.0 / 440.0)));
}

TEST_CASE ("Key and pitch bend", "[midi-out]")
{
    const auto exact = keyAndBend (64.0, 2.0);
    CHECK (exact.key == 64);
    CHECK (exact.bend == 8192);

    // A quarter tone up with a 2-semitone range: a quarter of the way up.
    const auto quarter = keyAndBend (64.5, 2.0);
    CHECK (quarter.key == 65); // rounds to the closest key, bends down
    CHECK (quarter.bend == 8192 - 2048);
    CHECK (std::abs (quarter.errorCents) < 0.01);

    // MPE range: 48 semitones, still sub-cent.
    const auto mpe = keyAndBend (60.0 + 12.0 / 31.0, 48.0);
    CHECK (mpe.key == 60);
    CHECK (std::abs (mpe.errorCents) < 0.5);

    // Out of the MIDI range: clamped, the error says how much.
    const auto high = keyAndBend (140.0, 2.0);
    CHECK (high.key == 127);
    CHECK (high.errorCents > 1000.0);
}

TEST_CASE ("MIDI messages bytes", "[midi-out]")
{
    CHECK (noteOn (1, 60, 100) == Message { 0x90, 60, 100 });
    CHECK (noteOn (16, 60, 0) == Message { 0x9f, 60, 1 }); // velocity 0 would be a note-off
    CHECK (noteOff (3, 61) == Message { 0x82, 61, 0 });
    CHECK (pitchBend (2, 8192) == Message { 0xe1, 0x00, 0x40 });
    CHECK (pitchBend (2, 16383) == Message { 0xe1, 0x7f, 0x7f });

    const auto rpn = pitchBendRangeRpn (2, 48);
    REQUIRE (rpn.size() == 6);
    CHECK (rpn[0] == Message { 0xb1, 101, 0 });
    CHECK (rpn[1] == Message { 0xb1, 100, 0 });
    CHECK (rpn[2] == Message { 0xb1, 6, 48 });
    CHECK (rpn[5] == Message { 0xb1, 100, 127 }); // RPN closed

    const auto mcm = mpeConfiguration (15);
    CHECK (mcm[0] == Message { 0xb0, 101, 0 });
    CHECK (mcm[1] == Message { 0xb0, 100, 6 });
    CHECK (mcm[2] == Message { 0xb0, 6, 15 });
}

TEST_CASE ("MIDI Tuning Standard frequencies", "[midi-out]")
{
    // Examples of the MTS specification.
    CHECK (mtsFrequency (60.0) == std::array<std::uint8_t, 3> { 0x3c, 0x00, 0x00 });
    CHECK (mtsFrequency (69.0) == std::array<std::uint8_t, 3> { 0x45, 0x00, 0x00 });
    const auto f = mtsFrequency (60.5);
    CHECK (f == std::array<std::uint8_t, 3> { 0x3c, 0x40, 0x00 });
    CHECK (mtsPitch (f[0], f[1], f[2]) == Approx (60.5));
    // 7F 7F 7F is reserved ("no change").
    CHECK (mtsFrequency (200.0) == std::array<std::uint8_t, 3> { 0x7f, 0x7f, 0x7e });
    // Resolution: 100 / 16384 cents.
    const double p = 60.0 + 12.0 / 31.0;
    const auto g = mtsFrequency (p);
    CHECK (std::abs (mtsPitch (g[0], g[1], g[2]) - p) * 100.0 < 0.01);

    const std::pair<int, double> change { 61, 60.5 };
    const auto sysex = mtsSingleNoteTuning ({ &change, 1 });
    CHECK (sysex == Message { 0xf0, 0x7f, 0x7f, 0x08, 0x02, 0x00, 0x01, 61, 0x3c, 0x40, 0x00, 0xf7 });
}

TEST_CASE ("Nearest 12-TET keys keep the old behaviour", "[midi-out]")
{
    MicrotonalEncoder twelve ({ OutputMode::nearest12 }, theory::Tuning());
    CHECK (twelve.start().empty());
    CHECK (twelve.noteOn (60) == std::vector<Message> { noteOn (1, 60, 100) });
    CHECK (twelve.noteOff (60) == std::vector<Message> { noteOff (1, 60) });
    CHECK_FALSE (twelve.approximated());

    // 31-TET: C and C half-sharp (one step) both round to key 60; it sounds
    // once and stops when both are released.
    MicrotonalEncoder rounded ({ OutputMode::nearest12 }, theory::Tuning::equal (31));
    CHECK (rounded.noteOn (155).size() == 1);
    CHECK (rounded.noteOn (156).empty());
    CHECK (rounded.approximated());
    CHECK (rounded.noteOff (155).empty());
    CHECK (rounded.noteOff (156) == std::vector<Message> { noteOff (1, 60) });
}

TEST_CASE ("Pitch bend per channel plays 31-TET in tune", "[midi-out]")
{
    const auto t31 = theory::Tuning::equal (31);
    OutputSettings s;
    s.mode = OutputMode::pitchBend;
    s.firstChannel = 1;
    s.lastChannel = 8;
    s.bendRange = 2;
    MicrotonalEncoder enc (s, t31);

    Receiver synth;
    synth.range = 2.0;
    const auto setup = enc.start();
    // RPN 0 + centred bend on each of the 8 channels.
    CHECK (setup.size() == 8 * 7);
    CHECK (s.noteChannels() == std::vector<int> { 1, 2, 3, 4, 5, 6, 7, 8 });
    synth.feed (setup);

    // A neutral chord (C, Ed, G in 31-TET: steps 0, 9, 18) plus C half-sharp.
    const std::vector<int> chord { 155, 164, 173, 156 };
    std::set<int> channelsUsed;
    for (const int n : chord)
    {
        const auto msgs = enc.noteOn (n, 90);
        for (const auto& m : msgs)
            if (isNoteOn (m))
                channelsUsed.insert (channelOf (m));
        synth.feed (msgs);
    }
    REQUIRE (synth.played.size() == chord.size());
    for (std::size_t i = 0; i < chord.size(); ++i)
        CHECK (std::abs (synth.played[i] - midiPitchOf (t31, chord[i])) * 100.0 < 0.1);
    CHECK_FALSE (enc.approximated());

    // Every note needs another bend (G is 696.8 cents in 31-TET): a channel each.
    CHECK (channelsUsed.size() == chord.size());
    CHECK (enc.notesOn() == std::vector<int> { 155, 156, 164, 173 });

    // Releasing gives note-offs on the right channels.
    const auto off = enc.allNotesOff();
    CHECK (std::count_if (off.begin(), off.end(), isNoteOff) == 4);
    CHECK (enc.notesOn().empty());
}

TEST_CASE ("Pitch bend leaves the drum channel out", "[midi-out]")
{
    OutputSettings s;
    s.mode = OutputMode::pitchBend;
    const auto channels = s.noteChannels();
    CHECK (channels.size() == 15);
    CHECK (std::find (channels.begin(), channels.end(), 10) == channels.end());
    s.firstChannel = s.lastChannel = 10;
    CHECK (s.noteChannels() == std::vector<int> { 10 });
}

TEST_CASE ("Notes with the same bend share a channel when channels run out", "[midi-out]")
{
    // 24-TET (quarter tones) on two channels: every quarter-tone note needs the
    // same bend, every semitone note none.
    OutputSettings s;
    s.mode = OutputMode::pitchBend;
    s.firstChannel = 1;
    s.lastChannel = 2;
    MicrotonalEncoder enc (s, theory::Tuning::equal (24));
    Receiver synth;
    synth.feed (enc.start());

    for (const int n : { 120, 121, 128, 129, 134 }) // C, C+, E, E+, G
        synth.feed (enc.noteOn (n));
    REQUIRE (synth.played.size() == 5);
    for (std::size_t i = 0; i < 5; ++i)
        CHECK (synth.played[i] == Approx (midiPitchOf (theory::Tuning::equal (24), std::vector<int> { 120, 121, 128, 129, 134 }[i])).margin (0.001));
}

TEST_CASE ("Stealing the oldest note when every channel is taken", "[midi-out]")
{
    OutputSettings s;
    s.mode = OutputMode::pitchBend;
    s.firstChannel = 1;
    s.lastChannel = 2;
    MicrotonalEncoder enc (s, theory::Tuning::equal (31));
    enc.noteOn (155 + 1);
    enc.noteOn (155 + 2);
    const auto third = enc.noteOn (155 + 3);
    // The oldest note (156) is released before the new one plays on its channel.
    REQUIRE_FALSE (third.empty());
    CHECK (isNoteOff (third.front()));
    CHECK (enc.notesOn() == std::vector<int> { 157, 158 });
}

TEST_CASE ("MPE lower zone", "[midi-out]")
{
    OutputSettings s;
    s.mode = OutputMode::mpe;
    s.mpeMemberChannels = 15;
    s.mpeBendRange = 48;
    const auto t19 = theory::Tuning::equal (19);
    MicrotonalEncoder enc (s, t19);

    const auto setup = enc.start();
    // MCM on channel 1 first.
    CHECK (setup[1] == Message { 0xb0, 100, 6 });
    CHECK (setup[2] == Message { 0xb0, 6, 15 });

    Receiver synth;
    synth.range = 48.0;
    synth.feed (setup);
    // A 19-TET major scale: notes never go on the master channel.
    for (const int step : { 0, 3, 6, 8, 11, 14, 17 })
    {
        const auto msgs = enc.noteOn (95 + step);
        for (const auto& m : msgs)
            if (isNoteOn (m))
                CHECK (channelOf (m) >= 2);
        synth.feed (msgs);
        synth.feed (enc.noteOff (95 + step));
    }
    REQUIRE (synth.played.size() == 7);
    for (std::size_t i = 0; i < 7; ++i)
        CHECK (std::abs (synth.played[i] - midiPitchOf (t19, 95 + std::vector<int> { 0, 3, 6, 8, 11, 14, 17 }[i])) * 100.0 < 0.5);
}

TEST_CASE ("MTS SysEx retunes keys before playing them", "[midi-out]")
{
    OutputSettings s;
    s.mode = OutputMode::mtsSysex;
    s.channel = 1;
    const auto t31 = theory::Tuning::equal (31);
    MicrotonalEncoder enc (s, t31);
    CHECK (enc.start().empty());

    Receiver synth;
    const std::vector<int> notes { 155, 156, 157, 158, 186 }; // C, C half-sharp, C#, Db, C5
    for (const int n : notes)
        synth.feed (enc.noteOn (n));
    REQUIRE (synth.played.size() == notes.size());
    for (std::size_t i = 0; i < notes.size(); ++i)
        CHECK (std::abs (synth.played[i] - midiPitchOf (t31, notes[i])) * 100.0 < 0.01);

    // Middle C needs no retuning: key 60 already plays it.
    MicrotonalEncoder plain (s, t31);
    CHECK (plain.noteOn (155) == std::vector<Message> { noteOn (1, 60, 100) });

    // A released key keeps its tuning and is reused without a new SysEx.
    MicrotonalEncoder again (s, t31);
    const auto first = again.noteOn (156);
    CHECK (first.size() == 2);
    again.noteOff (156);
    CHECK (again.noteOn (156).size() == 1);
}

TEST_CASE ("Mapped keys follow the exported .kbm", "[midi-out]")
{
    const auto t31 = theory::Tuning::equal (31);
    CHECK (mappedKey (t31, 155) == 60);
    CHECK (mappedKey (t31, 156) == 61);

    const auto hz = mappedKeyFrequencies (t31);
    CHECK (hz[60] == Approx (t31.frequencyOf (155)));
    CHECK (hz[91] == Approx (2.0 * hz[60])); // 31 keys per octave

    OutputSettings s;
    s.mode = OutputMode::mappedKeys;
    s.channel = 2;
    MicrotonalEncoder enc (s, t31);
    CHECK (enc.noteOn (156) == std::vector<Message> { noteOn (2, 61, 100) });
    // Beyond the 128 keys: clamped, flagged.
    enc.noteOn (155 + 100);
    CHECK (enc.approximated());
}

TEST_CASE ("Retriggering a note releases it first", "[midi-out]")
{
    OutputSettings s;
    s.mode = OutputMode::pitchBend;
    MicrotonalEncoder enc (s, theory::Tuning::equal (19));
    enc.noteOn (96);
    const auto again = enc.noteOn (96);
    REQUIRE (again.size() >= 2);
    CHECK (isNoteOff (again.front()));
    CHECK (enc.notesOn() == std::vector<int> { 96 });
}
