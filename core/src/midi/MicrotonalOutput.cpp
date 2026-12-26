#include "mbox/midi/MicrotonalOutput.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace mbox::midi
{

namespace
{
    constexpr int kCentre = 8192;
    constexpr int kDrumChannel = 10;
    constexpr double kMaxMtsPitch = 127.0 + 16382.0 / 16384.0; // 7F 7F 7F means "no change"

    int clampChannel (int channel) noexcept { return std::clamp (channel, 1, 16); }
    std::uint8_t data7 (int value) noexcept { return static_cast<std::uint8_t> (std::clamp (value, 0, 127)); }
    std::uint8_t status (int kind, int channel) noexcept { return static_cast<std::uint8_t> (kind | (clampChannel (channel) - 1)); }
} // namespace

std::vector<int> OutputSettings::noteChannels() const
{
    std::vector<int> result;
    switch (mode)
    {
        case OutputMode::pitchBend:
        {
            const int a = clampChannel (std::min (firstChannel, lastChannel));
            const int b = clampChannel (std::max (firstChannel, lastChannel));
            // Channel 10 is the General MIDI drum channel: left out, unless it is the only one.
            for (int c = a; c <= b; ++c)
                if (c != kDrumChannel || a == b)
                    result.push_back (c);
            break;
        }
        case OutputMode::mpe:
            for (int c = 2; c <= 1 + std::clamp (mpeMemberChannels, 1, 15); ++c)
                result.push_back (c);
            break;
        case OutputMode::nearest12:
        case OutputMode::mtsSysex:
        case OutputMode::mappedKeys:
            result.push_back (clampChannel (channel));
            break;
    }
    return result;
}

// -- Pitches -----------------------------------------------------------------

double midiPitchOfFrequency (double hz) noexcept
{
    return hz > 0.0 ? 69.0 + 12.0 * std::log2 (hz / 440.0) : 0.0;
}

double midiPitchOf (const theory::Tuning& tuning, int note) noexcept
{
    return midiPitchOfFrequency (tuning.frequencyOf (note));
}

KeyAndBend keyAndBend (double midiPitch, double bendRangeSemitones) noexcept
{
    KeyAndBend result;
    const double range = bendRangeSemitones > 0.0 ? bendRangeSemitones : 2.0;
    result.key = std::clamp (static_cast<int> (std::lround (midiPitch)), 0, 127);
    const double offset = midiPitch - result.key;
    result.bend = std::clamp (kCentre + static_cast<int> (std::lround (offset / range * kCentre)), 0, 16383);
    const double played = result.key + (result.bend - kCentre) / static_cast<double> (kCentre) * range;
    result.errorCents = (midiPitch - played) * 100.0;
    return result;
}

int mappedKey (const theory::Tuning& tuning, int note) noexcept
{
    return note - tuning.middleC() + 60;
}

std::array<double, 128> mappedKeyFrequencies (const theory::Tuning& tuning)
{
    std::array<double, 128> hz {};
    for (int key = 0; key < 128; ++key)
        hz[static_cast<std::size_t> (key)] = tuning.frequencyOf (key - 60 + tuning.middleC());
    return hz;
}

// -- Messages ----------------------------------------------------------------

Message noteOn (int channel, int key, int velocity)
{
    return { status (0x90, channel), data7 (key), data7 (std::max (1, velocity)) };
}

Message noteOff (int channel, int key)
{
    return { status (0x80, channel), data7 (key), 0 };
}

Message pitchBend (int channel, int value)
{
    const int v = std::clamp (value, 0, 16383);
    return { status (0xe0, channel), static_cast<std::uint8_t> (v & 0x7f), static_cast<std::uint8_t> (v >> 7) };
}

Message controlChange (int channel, int controller, int value)
{
    return { status (0xb0, channel), data7 (controller), data7 (value) };
}

std::vector<Message> pitchBendRangeRpn (int channel, int semitones)
{
    return { controlChange (channel, 101, 0), controlChange (channel, 100, 0),
             controlChange (channel, 6, semitones), controlChange (channel, 38, 0),
             controlChange (channel, 101, 127), controlChange (channel, 100, 127) };
}

std::vector<Message> mpeConfiguration (int memberChannels)
{
    return { controlChange (1, 101, 0), controlChange (1, 100, 6),
             controlChange (1, 6, std::clamp (memberChannels, 0, 15)),
             controlChange (1, 101, 127), controlChange (1, 100, 127) };
}

std::array<std::uint8_t, 3> mtsFrequency (double midiPitch) noexcept
{
    const double p = std::clamp (midiPitch, 0.0, kMaxMtsPitch);
    int semitone = static_cast<int> (std::floor (p));
    int fraction = static_cast<int> (std::lround ((p - semitone) * 16384.0));
    if (fraction >= 16384)
    {
        ++semitone;
        fraction = 0;
    }
    if (semitone >= 127 && fraction > 16382)
        fraction = 16382;
    return { static_cast<std::uint8_t> (semitone), static_cast<std::uint8_t> (fraction >> 7), static_cast<std::uint8_t> (fraction & 0x7f) };
}

double mtsPitch (std::uint8_t semitone, std::uint8_t msb, std::uint8_t lsb) noexcept
{
    return semitone + ((msb & 0x7f) * 128 + (lsb & 0x7f)) / 16384.0;
}

Message mtsSingleNoteTuning (std::span<const std::pair<int, double>> keyPitches, int deviceId, int program)
{
    const auto count = std::min<std::size_t> (keyPitches.size(), 127);
    Message m { 0xf0, 0x7f, data7 (deviceId), 0x08, 0x02, data7 (program), static_cast<std::uint8_t> (count) };
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto [key, pitch] = keyPitches[i];
        const auto f = mtsFrequency (pitch);
        m.insert (m.end(), { data7 (key), f[0], f[1], f[2] });
    }
    m.push_back (0xf7);
    return m;
}

// -- Encoder -----------------------------------------------------------------

MicrotonalEncoder::MicrotonalEncoder (OutputSettings s, theory::Tuning t)
    : config (std::move (s)), scale (std::move (t))
{
    for (const int c : config.noteChannels())
        channels.push_back ({ c, kCentre, 0, 0 });
    for (int k = 0; k < 128; ++k)
        keys[static_cast<std::size_t> (k)].pitch = k;
}

std::vector<Message> MicrotonalEncoder::start() const
{
    std::vector<Message> out;
    auto append = [&] (std::vector<Message> more) { out.insert (out.end(), more.begin(), more.end()); };

    if (config.mode == OutputMode::pitchBend)
    {
        for (const auto& c : channels)
        {
            append (pitchBendRangeRpn (c.channel, config.bendRange));
            out.push_back (pitchBend (c.channel, kCentre));
        }
    }
    else if (config.mode == OutputMode::mpe)
    {
        append (mpeConfiguration (static_cast<int> (channels.size())));
        for (const auto& c : channels)
        {
            append (pitchBendRangeRpn (c.channel, config.mpeBendRange));
            out.push_back (pitchBend (c.channel, kCentre));
        }
    }
    return out;
}

void MicrotonalEncoder::noteError (double cents) noexcept
{
    worstError = std::max (worstError, std::abs (cents));
}

std::vector<Message> MicrotonalEncoder::noteOn (int note, int velocity)
{
    std::vector<Message> out;
    // Retrigger: a note already on is released first.
    for (std::size_t i = 0; i < voices.size(); ++i)
        if (voices[i].note == note)
        {
            out = release (i);
            break;
        }

    std::vector<Message> more;
    switch (config.mode)
    {
        case OutputMode::pitchBend:
        case OutputMode::mpe:
            more = playOnChannels (note, velocity);
            break;
        case OutputMode::mtsSysex:
            more = playWithTuningChange (note, velocity);
            break;
        case OutputMode::nearest12:
        {
            // Rounded with the tuning's own concert A, so a 432 Hz tuning keeps its keys.
            const double pitch = 69.0 + 12.0 * std::log2 (scale.frequencyOf (note) / scale.concertA());
            const int key = static_cast<int> (std::lround (pitch));
            noteError ((pitch - key) * 100.0);
            more = playOnKey (note, velocity, config.channel, key);
            break;
        }
        case OutputMode::mappedKeys:
            more = playOnKey (note, velocity, config.channel, mappedKey (scale, note));
            break;
    }
    out.insert (out.end(), more.begin(), more.end());
    return out;
}

std::vector<Message> MicrotonalEncoder::playOnKey (int note, int velocity, int channel, int key)
{
    if (key < 0 || key > 127)
    {
        // Out of the keyboard: clamped to its last key.
        noteError (1200.0);
        key = std::clamp (key, 0, 127);
    }
    auto& k = keys[static_cast<std::size_t> (key)];
    voices.push_back ({ note, clampChannel (channel), key, ++clock });
    // Two notes of the tuning on one key (rounding): the key sounds once, until both are released.
    if (k.voices++ > 0)
        return {};
    return { midi::noteOn (channel, key, velocity) };
}

std::vector<Message> MicrotonalEncoder::playOnChannels (int note, int velocity)
{
    std::vector<Message> out;
    if (channels.empty())
        return out;

    const double range = config.mode == OutputMode::mpe ? config.mpeBendRange : config.bendRange;
    const auto target = keyAndBend (midiPitchOf (scale, note), range);
    noteError (target.errorCents);

    auto holdsKey = [&] (int channel, int key)
    {
        return std::any_of (voices.begin(), voices.end(), [&] (const Voice& v) { return v.channel == channel && v.key == key; });
    };
    auto leastRecent = [&] (auto&& accept) -> ChannelState*
    {
        ChannelState* best = nullptr;
        for (auto& c : channels)
            if (accept (c) && (best == nullptr || c.lastUsed < best->lastUsed))
                best = &c;
        return best;
    };

    // 1. A free channel already bent right, 2. the free channel unused the longest,
    // 3. a busy channel with the same bend (the bend is per channel), 4. steal the oldest note.
    ChannelState* chosen = leastRecent ([&] (const ChannelState& c) { return c.voices == 0 && c.bend == target.bend; });
    if (chosen == nullptr)
        chosen = leastRecent ([] (const ChannelState& c) { return c.voices == 0; });
    if (chosen == nullptr)
        chosen = leastRecent ([&] (const ChannelState& c) { return c.bend == target.bend && ! holdsKey (c.channel, target.key); });
    if (chosen == nullptr)
    {
        const auto oldest = std::min_element (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b) { return a.order < b.order; });
        const int channel = oldest->channel;
        for (std::size_t i = voices.size(); i-- > 0;)
            if (voices[i].channel == channel)
            {
                auto off = release (i);
                out.insert (out.end(), off.begin(), off.end());
            }
        chosen = leastRecent ([channel] (const ChannelState& c) { return c.channel == channel; });
    }

    if (chosen->bend != target.bend)
    {
        out.push_back (pitchBend (chosen->channel, target.bend));
        chosen->bend = target.bend;
    }
    ++chosen->voices;
    chosen->lastUsed = ++clock;
    voices.push_back ({ note, chosen->channel, target.key, clock });
    out.push_back (midi::noteOn (chosen->channel, target.key, velocity));
    return out;
}

std::vector<Message> MicrotonalEncoder::playWithTuningChange (int note, int velocity)
{
    std::vector<Message> out;
    const double pitch = midiPitchOf (scale, note);
    noteError ((pitch - std::clamp (pitch, 0.0, kMaxMtsPitch)) * 100.0);
    const double clamped = std::clamp (pitch, 0.0, kMaxMtsPitch);
    const auto encoded = mtsFrequency (clamped);
    const double sent = mtsPitch (encoded[0], encoded[1], encoded[2]);

    // A free key already tuned to the pitch, else the free key closest to it
    // (the synth's key tracking, velocity layers... stay sensible), else the oldest note's key.
    int chosen = -1;
    double bestDistance = std::numeric_limits<double>::max();
    for (int k = 0; k < 128; ++k)
    {
        const auto& state = keys[static_cast<std::size_t> (k)];
        if (state.voices > 0)
            continue;
        if (std::abs (state.pitch - sent) < 1.0e-6)
        {
            chosen = k;
            break;
        }
        const double distance = std::abs (k - clamped) + (state.lastUsed > 0 ? 1.0e-3 * static_cast<double> (state.lastUsed) / static_cast<double> (clock + 1) : 0.0);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            chosen = k;
        }
    }
    if (chosen < 0)
    {
        const auto oldest = std::min_element (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b) { return a.order < b.order; });
        chosen = oldest->key;
        out = release (static_cast<std::size_t> (oldest - voices.begin()));
    }

    auto& key = keys[static_cast<std::size_t> (chosen)];
    if (std::abs (key.pitch - sent) >= 1.0e-6)
    {
        const std::pair<int, double> change { chosen, clamped };
        out.push_back (mtsSingleNoteTuning ({ &change, 1 }, config.mtsDeviceId));
        key.pitch = sent;
    }
    ++key.voices;
    key.lastUsed = ++clock;
    voices.push_back ({ note, clampChannel (config.channel), chosen, clock });
    out.push_back (midi::noteOn (config.channel, chosen, velocity));
    return out;
}

std::vector<Message> MicrotonalEncoder::release (std::size_t index)
{
    const Voice v = voices[index];
    voices.erase (voices.begin() + static_cast<std::ptrdiff_t> (index));
    ++clock;

    if (config.mode == OutputMode::pitchBend || config.mode == OutputMode::mpe)
    {
        for (auto& c : channels)
            if (c.channel == v.channel)
            {
                c.voices = std::max (0, c.voices - 1);
                c.lastUsed = clock;
            }
        return { midi::noteOff (v.channel, v.key) };
    }

    auto& k = keys[static_cast<std::size_t> (v.key)];
    k.voices = std::max (0, k.voices - 1);
    k.lastUsed = clock;
    if (k.voices > 0)
        return {};
    return { midi::noteOff (v.channel, v.key) };
}

std::vector<Message> MicrotonalEncoder::noteOff (int note)
{
    for (std::size_t i = 0; i < voices.size(); ++i)
        if (voices[i].note == note)
            return release (i);
    return {};
}

std::vector<Message> MicrotonalEncoder::allNotesOff()
{
    std::vector<Message> out;
    while (! voices.empty())
    {
        auto off = release (voices.size() - 1);
        out.insert (out.end(), off.begin(), off.end());
    }
    return out;
}

std::vector<int> MicrotonalEncoder::notesOn() const
{
    std::vector<int> notes;
    for (const auto& v : voices)
        notes.push_back (v.note);
    std::sort (notes.begin(), notes.end());
    return notes;
}

std::string modeName (OutputMode mode)
{
    switch (mode)
    {
        case OutputMode::nearest12:  return tr ("12-TET arrondi");
        case OutputMode::pitchBend:  return tr ("Pitch bend multicanal");
        case OutputMode::mpe:        return "MPE";
        case OutputMode::mtsSysex:   return tr ("MTS SysEx (accord par note)");
        case OutputMode::mappedKeys: return tr ("Touches mappées (MTS-ESP / Scala)");
    }
    return {};
}

} // namespace mbox::midi
