#pragma once

#include <mbox/sound/Instruments.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <span>
#include <vector>

namespace mbox::sound
{

/**
    Piano / guitar voices played from the UI (click on a key, a fret, a chord
    of the tonal map, "Play" of the composition). Rendered by the
    SpectrumEngine next to the additive synth, so the spectrogram sees them too.

    UI thread (single producer): play() / playChord() / stopAll().
    Audio thread: prepare() / render().
    Events go through a lock-free FIFO and are scheduled sample-accurately by
    the core VoicePool, so strums and progressions keep their timing.
*/
class InstrumentPlayer
{
public:
    InstrumentPlayer() = default;

    // -- UI thread -------------------------------------------------------------

    /** One note. delay / length in seconds; length <= 0 lets the note ring out. */
    void play (double frequencyHz, Instrument instrument, float velocity = 0.8f, double delaySeconds = 0.0, double lengthSeconds = 0.0);

    /**
        Several notes at once (frequencies low to high). A guitar chord is
        strummed (strumSeconds between strings), a piano chord is struck together,
        unless it is `rolled`.
        intonationCents: see `intonation`, one per note (may be empty).
    */
    void playChord (std::span<const double> frequenciesHz, Instrument instrument, float velocity = 0.75f,
                    double delaySeconds = 0.0, double lengthSeconds = 0.0, double strumSeconds = 0.018,
                    std::span<const double> intonationCents = {}, bool rolled = false);

    /**
        Notes on the audio clock (getSamplePosition()), for sequencers that
        schedule ahead (rhythm tab): the timing does not depend on when the UI
        thread runs. An event already in the past plays at once.
    */
    void playAt (double frequencyHz, Instrument instrument, float velocity, std::int64_t atSample, double lengthSeconds = 0.0);
    void playDrumAt (Drum drum, float velocity, std::int64_t atSample);

    /** A drum hit `delaySeconds` from now (as play()). */
    void playDrum (Drum drum, float velocity, double delaySeconds = 0.0);

    /** Samples rendered by the audio thread so far (the clock of playAt). */
    std::int64_t getSamplePosition() const noexcept { return position.load(); }
    double getSampleRate() const noexcept { return sampleRate.load(); }

    /** Cancels scheduled notes and damps everything that sounds. */
    void stopAll();

    /** When false, play() and playChord() do nothing. */
    std::atomic<bool> enabled { true };

    /** Share of the notes' intonationCents that is heard (0 = as tuned, 1 = pure); the notes sounding glide to it. */
    std::atomic<float> intonation { 0.0f };

    // -- Audio thread ----------------------------------------------------------

    void prepare (double sampleRate);

    /**
        Notes decided on the audio thread itself (HostPlayback), before
        render(): cut() silences everything heard or scheduled so far,
        playInBlock() starts a note `startSample` samples into the block.
    */
    void cut() noexcept;
    void playInBlock (const NoteEvent&) noexcept;

    /** Adds the voices to `mono` (numSamples samples). */
    void render (float* mono, int numSamples) noexcept;

private:
    struct Command
    {
        NoteEvent event;
        std::int64_t at = -1; // >= 0: absolute sample time (playAt), event.startSample is then ignored
        bool stop = false;
    };

    void push (const Command&);
    void takeCommands() noexcept; // audio thread: hands the UI's events over to the pool

    std::atomic<double> sampleRate { 44100.0 };
    std::atomic<std::int64_t> position { 0 };
    static constexpr int kMaxCommands = 16384;
    juce::AbstractFifo fifo { kMaxCommands };
    std::vector<Command> commands = std::vector<Command> (kMaxCommands); // room for a whole progression played with an accompaniment pattern
    VoicePool pool;
};

} // namespace mbox::sound
