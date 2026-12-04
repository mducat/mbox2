#pragma once

// Pure C++ port of the note model of Basic Pitch (Spotify, ICASSP 2022,
// Apache License 2.0, github.com/spotify/basic-pitch): a small CNN on a
// harmonic constant-Q transform that gives, every 11.6 ms, the probability
// that each of the 88 piano keys sounds. Weights in BasicPitchWeights.inc
// (tools/export_basic_pitch.py).

#include <array>
#include <functional>
#include <span>
#include <vector>

namespace mbox::analysis::detail
{

struct NotePosteriorgram
{
    static constexpr double sampleRate = 22050.0;
    static constexpr int lowestMidiNote = 21; // A0; column k is MIDI note 21 + k
    std::vector<double> times;                 // seconds, one per frame
    std::vector<std::array<float, 88>> frames; // probability that the key sounds
};

// audio: mono, at NotePosteriorgram::sampleRate. progress (0..1) returns false
// to cancel, which gives an empty result.
NotePosteriorgram transcribeNotes (std::span<const float> audio, const std::function<bool (double)>& progress = {});

} // namespace mbox::analysis::detail
