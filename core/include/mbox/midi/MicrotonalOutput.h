#pragma once

#include "mbox/theory/Tuning.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

/**
    Microtonal MIDI output: playing the notes of any tuning (19-TET, 31-TET,
    just intonation...) on a synthesizer that only knows 12-TET MIDI keys.

    MIDI notes are 128 keys tuned in semitones. Four ways around it, from the
    most compatible to the most precise:

      - nearest12   : each note is rounded to the closest 12-TET key (what
                      every synth plays, but 19 / 31-TET collapse onto 12).
      - pitchBend   : each note gets the closest key plus a pitch bend, on a
                      channel of its own (channels are shared only by notes
                      with the same bend; channel 10, General MIDI drums, is
                      skipped). Any multitimbral synth whose channels are set
                      to the same sound and bend range.
      - mpe         : the same over an MPE lower zone (master channel 1,
                      member channels 2..16, bend range 48 semitones by
                      default); the zone and the range are announced with
                      RPNs. Surge XT, Vital, Pigments, Equator, Kontakt...
      - mtsSysex    : one channel; before each note a MIDI Tuning Standard
                      real-time "single note tuning change" retunes the key
                      that will play it (keys are allocated dynamically).
      - mappedKeys  : one key per note of the tuning, middle C on key 60
                      (key = note - 5N + 60, the mapping of the exported .kbm),
                      no bend. For a synth tuned to the same scale: by the
                      plugin as an MTS-ESP master, or a loaded .scl / .kbm.

    Everything here is JUCE-free: messages are raw bytes (short messages and
    SysEx), used both by the live output of the plugin and by the MIDI file
    export. Pitches are "MIDI pitches": fractional 12-TET key numbers at
    A4 = 440 Hz (69 + 12 log2 (f / 440)), so a tuning with another concert A
    really sounds at its pitch.
*/
namespace mbox::midi
{

enum class OutputMode
{
    nearest12,
    pitchBend,
    mpe,
    mtsSysex,
    mappedKeys
};

/** How the notes are sent. Channels are 1..16. */
struct OutputSettings
{
    OutputMode mode = OutputMode::nearest12;

    int channel = 1;                         // nearest12, mtsSysex, mappedKeys
    int firstChannel = 1, lastChannel = 16;  // pitchBend: channels used (10, the drum channel, is skipped)
    int bendRange = 2;                       // pitchBend: semitones, set on the synth (and sent by RPN 0)
    int mpeMemberChannels = 15;              // mpe: lower zone, member channels 2..1 + n (1..15)
    int mpeBendRange = 48;                   // mpe: member channel bend range (MPE default)
    int mtsDeviceId = 0x7f;                  // mtsSysex: SysEx device id, 0x7f = every device

    /** Channels the notes can go to, in use order. */
    std::vector<int> noteChannels() const;

    friend bool operator== (const OutputSettings&, const OutputSettings&) = default;
};

/** A raw MIDI message: a short message (2-3 bytes) or a complete SysEx (F0 ... F7). */
using Message = std::vector<std::uint8_t>;

// -- Pitches -----------------------------------------------------------------

/** MIDI pitch (fractional 12-TET key at A4 = 440 Hz) of a frequency. */
double midiPitchOfFrequency (double hz) noexcept;

/** MIDI pitch of a note of a tuning (concert A of the tuning included). */
double midiPitchOf (const theory::Tuning&, int note) noexcept;

/** A key and a pitch bend that together sound a MIDI pitch. */
struct KeyAndBend
{
    int key = 60;        // 0..127
    int bend = 8192;     // 0..16383, 8192 = no bend
    double errorCents = 0.0; // what is still off (key out of range, bend resolution)
};

/** The closest key, and the bend that corrects it, for a synth whose bend range is `bendRangeSemitones`. */
KeyAndBend keyAndBend (double midiPitch, double bendRangeSemitones) noexcept;

/** Key of a note in mappedKeys mode (note - middle C + 60), possibly outside 0..127. */
int mappedKey (const theory::Tuning&, int note) noexcept;

/**
    Frequencies of the 128 keys in mappedKeys mode (for an MTS-ESP master):
    key k plays the note k - 60 + middle C of the tuning.
*/
std::array<double, 128> mappedKeyFrequencies (const theory::Tuning&);

// -- Messages ----------------------------------------------------------------

Message noteOn (int channel, int key, int velocity);
Message noteOff (int channel, int key);
Message pitchBend (int channel, int value);
Message controlChange (int channel, int controller, int value);

/** RPN 0 (pitch bend sensitivity): sets the bend range of a channel, then closes the RPN. */
std::vector<Message> pitchBendRangeRpn (int channel, int semitones);

/**
    MPE configuration message (RPN 6 on the master channel 1): a lower zone
    with `memberChannels` member channels (0 switches MPE off).
*/
std::vector<Message> mpeConfiguration (int memberChannels);

/** The three data bytes of an MTS frequency (semitone + 14-bit fraction). Pitches outside the MIDI range are clamped. */
std::array<std::uint8_t, 3> mtsFrequency (double midiPitch) noexcept;

/** Pitch encoded by mtsFrequency (inverse, for tests and import). */
double mtsPitch (std::uint8_t semitone, std::uint8_t msb, std::uint8_t lsb) noexcept;

/**
    MIDI Tuning Standard real-time single note tuning change
    (F0 7F dev 08 02 program n [key xx yy zz]... F7): retunes the given keys
    to their MIDI pitches (at most 127 keys per message).
*/
Message mtsSingleNoteTuning (std::span<const std::pair<int, double>> keyPitches, int deviceId = 0x7f, int program = 0);

// -- Encoder -----------------------------------------------------------------

/**
    Turns note-on / note-off of notes of a tuning into MIDI messages for the
    chosen mode. Stateful (channels, bends and keys in use): one encoder per
    output stream. Plain C++, not real-time safe (it allocates).

    A note already on is retriggered (released then played again). When no
    channel is free (pitchBend / mpe) the oldest note is stolen; when no key
    is free (mtsSysex) the oldest one is.
*/
class MicrotonalEncoder
{
public:
    explicit MicrotonalEncoder (OutputSettings = {}, theory::Tuning = {});

    const OutputSettings& settings() const noexcept { return config; }
    const theory::Tuning& tuning() const noexcept { return scale; }

    /** Messages a receiver needs before the first note (bend ranges, MPE zone, centred bends). */
    std::vector<Message> start() const;

    std::vector<Message> noteOn (int note, int velocity = 100);
    std::vector<Message> noteOff (int note);

    /** Releases every note still on. */
    std::vector<Message> allNotesOff();

    /** Notes of the tuning currently on. */
    std::vector<int> notesOn() const;

    /** Largest pitch error of the notes played so far, in cents (rounding in nearest12, out of range...). */
    double maxErrorCents() const noexcept { return worstError; }

    /** True when some note did not sound at its pitch (more than one cent off). */
    bool approximated() const noexcept { return worstError > 1.0; }

private:
    struct Voice
    {
        int note = 0;    // note of the tuning
        int channel = 1;
        int key = 60;
        std::uint64_t order = 0; // when it started
    };

    struct ChannelState
    {
        int channel = 1;
        int bend = 8192;
        int voices = 0;
        std::uint64_t lastUsed = 0;
    };

    struct KeyState
    {
        double pitch = 0.0; // what the key is tuned to (mtsSysex)
        int voices = 0;
        std::uint64_t lastUsed = 0;
    };

    std::vector<Message> playOnChannels (int note, int velocity);
    std::vector<Message> playWithTuningChange (int note, int velocity);
    std::vector<Message> playOnKey (int note, int velocity, int channel, int key);
    std::vector<Message> release (std::size_t voiceIndex);
    void noteError (double cents) noexcept;

    OutputSettings config;
    theory::Tuning scale;
    std::vector<Voice> voices;
    std::vector<ChannelState> channels; // pitchBend / mpe
    std::array<KeyState, 128> keys {};  // mtsSysex (tuning of each key) and sharing count of keys
    std::uint64_t clock = 0;
    double worstError = 0.0;
};

/**
    Text event written at the start of a track exported with mappedKeys, so
    that reading the file back maps its keys to notes (key 60 = middle C).
*/
inline constexpr const char* kMappedKeysMarker = "Music Box 2 : touches mappees (do central = touche 60)";

/** French name of a mode, for menus. */
std::string modeName (OutputMode);

} // namespace mbox::midi
