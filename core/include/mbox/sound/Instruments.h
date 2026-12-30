#pragma once

#include <mbox/sound/Percussion.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

/**
    Sample-free instrument models (no JUCE dependency, real-time safe once
    constructed: nothing allocates after construction / prepare()).

    Every note is given as a frequency in Hz, never as a note number, so the
    models play any tuning exactly (12-TET, N-TET, just intonation...).

      - PluckedString: modal guitar string. Each partial has its own level
        (plucking point, softness of the finger, resonances of the body) and
        its own ring time: the high ones die out much sooner than the low ones,
        which is what tells a real string from a metallic one.
      - PianoTone: modal piano string. Inharmonic (stiff string) partials,
        hammer position / hardness spectrum, soundboard, two or three slightly
        detuned unison strings (beating + two-stage decay), hammer knock.
      - VoicePool: polyphonic player with a time-stamped event list, so a
        strum or a whole chord progression can be scheduled sample-accurately.
*/
namespace mbox::sound
{

enum class Instrument : std::uint8_t
{
    piano  = 0,
    guitar = 1,
    drum   = 2  // NoteEvent::drum says which one (frequencyHz is ignored)
};

/**
    Sum of exponentially decaying sines, the engine of both instruments.
    Each mode is a rotating vector, so its pitch and its decay can change while
    it sounds without a click, and its pitch is exact in the bass too.
    A mode is dropped once inaudible: a note costs less and less as it fades.
*/
class ModalBank
{
public:
    static constexpr int kMaxModes = 128;

    void clear (double sampleRate) noexcept;

    /** Adds amplitude * sin (2 pi f t + phase), falling by 60 dB in t60 seconds. Not tunable: retune() leaves it alone (body, knocks). */
    void add (double frequencyHz, double amplitude, double t60, double phase = 0.0, bool tunable = true) noexcept;

    /** Scales every amplitude added so far. */
    void scale (double gain) noexcept;

    /** From now on the modes die out at least this fast: t60 seconds in the bass, sooner in the treble. */
    void damp (double t60) noexcept;

    /** Moves the tunable modes to `ratio` times the frequency they were added with. */
    void retune (double ratio) noexcept;

    float next() noexcept;
    bool isActive() const noexcept { return count > 0; }

private:
    static constexpr int kLanes = 8; // modes computed together (SIMD)
    static constexpr int kCullInterval = 256;

    void updateCoefficients (int index) noexcept;
    void cull() noexcept;

    alignas (32) std::array<float, kMaxModes> re {}, im {}, rotRe {}, rotIm {};
    struct Mode
    {
        double w = 0.0;      // radians per sample, when added
        double logDecay = 0; // natural log of the gain per sample
        float level = 0.0f;  // current amplitude
        bool tunable = true;
    };
    std::array<Mode, kMaxModes> modes {};
    int count = 0, untilCull = kCullInterval;
    double sampleRate = 48000.0, ratio = 1.0;
};

/** Plucked guitar string and the body it drives. */
class PluckedString
{
public:
    static constexpr int kMaxPartials = 50;
    static constexpr double kPickPosition = 0.18; // along the string, by the hole; not a simple fraction, which would silence a partial (1/5: the pure third)
    static constexpr double kInharmonicity = 5.0e-5;

    /**
        Starts a note. velocity in 0..1 (louder and brighter), noiseSeed makes
        two plucks of the same note slightly different.
    */
    void start (double frequencyHz, double sampleRate, float velocity, std::uint32_t noiseSeed);

    /** Damps the string (fingers released): it dies out in ~ 0.2 s. */
    void release() noexcept;

    /** Bends the sounding note to `ratio` times the frequency it was started at. */
    void retune (double ratio) noexcept;

    float next() noexcept;
    bool isActive() const noexcept { return bank.isActive(); }

    /** Level (signed) the pluck gives to partial n, before the body colours it. */
    static double stringLevel (int n, double partialHz, double velocity, double pickPosition = kPickPosition) noexcept;

private:
    ModalBank bank;
    std::uint32_t noise = 1;
    float scrapeLevel = 0.0f, scrapeDecay = 0.0f, scrapeCoef = 0.0f, scrapeLow = 0.0f, scrapeBand = 0.0f; // finger leaving the string
    float attack = 0.0f, attackStep = 1.0f;
};

/** Modal (additive, inharmonic) piano tone. */
class PianoTone
{
public:
    static constexpr int kMaxPartials = 50;

    void start (double frequencyHz, double sampleRate, float velocity, std::uint32_t noiseSeed);

    /** Damper falls on the string: it dies out in ~ 0.2 s (bass notes ring a little longer). */
    void release() noexcept;

    /** Bends the sounding note, all its partials together, to `ratio` times the frequency it was started at. */
    void retune (double ratio) noexcept;

    float next() noexcept;
    bool isActive() const noexcept { return bank.isActive(); }

    /** Frequency of partial n (1-based) for a fundamental f0 and inharmonicity B (partial 1 = f0). */
    static double partialFrequency (double f0, int n, double inharmonicity) noexcept;

    /** Inharmonicity coefficient used for a fundamental (larger in the treble). */
    static double inharmonicityFor (double f0) noexcept;

    /** Level (signed) the hammer gives to partial n of a string tuned to f0, before the soundboard colours it. */
    static double stringLevel (int n, double partialHz, double f0, double velocity) noexcept;

private:
    ModalBank bank;
    double damperSeconds = 0.2;

    // Felt of the hammer: decaying low-passed noise.
    std::uint32_t noise = 1;
    float thumpLevel = 0.0f, thumpDecay = 0.0f, thumpState = 0.0f, thumpCoef = 0.0f;
    float attack = 0.0f, attackStep = 1.0f;
};

/** One note to play. */
struct NoteEvent
{
    double frequencyHz = 440.0;
    float velocity = 0.8f;
    Instrument instrument = Instrument::piano;
    std::int64_t startSample = 0;  // delay from "now" (when queued) in samples
    std::int64_t lengthSamples = 0; // time until release; <= 0 = let it ring out
    Drum drum = Drum::kick;         // Instrument::drum only (frequencyHz is then ignored)
    double intonationCents = 0.0;   // adaptive intonation: added to the pitch in proportion to VoicePool::intonation
};

/** The notes with a share `amount` (0..1) of their intonation written into their frequency, for a rendering that will not change it. */
void applyIntonation (std::vector<NoteEvent>& events, double amount);

/**
    Notes played together, `startSeconds` from now (frequencies in the order
    they are struck). A guitar chord is strummed (strumSeconds between
    strings), a piano chord is struck at once, unless it is `rolled`. lengthSeconds <= 0 lets it ring.
    `intonationCents`: NoteEvent::intonationCents of each note, in the same order (may be empty).
*/
std::vector<NoteEvent> chordEvents (std::span<const double> frequenciesHz, Instrument instrument, float velocity,
                                    double startSeconds, double lengthSeconds, double sampleRate, double strumSeconds = 0.018,
                                    std::span<const double> intonationCents = {}, bool rolled = false);

/**
    Polyphonic player. queue() adds events (they start after their delay),
    render() mixes the sounding voices into a mono buffer. Single thread: the
    owner hands events over from the UI thread (e.g. through a FIFO).
*/
class VoicePool
{
public:
    static constexpr int kNumVoices   = 32;
    static constexpr int kMaxPending  = 16384; // a whole progression is scheduled at once (arpeggios, tremolos: many notes per bar)

    VoicePool();

    void prepare (double sampleRate);

    /** Schedules a note; returns false (and drops it) when the pending list is full. */
    bool queue (const NoteEvent& event) noexcept;

    /** Cancels every pending event and quickly damps every sounding voice. */
    void stopAll() noexcept;

    /** Adds numSamples of output to `out` (mono). */
    void render (float* out, int numSamples) noexcept;

    int numActiveVoices() const noexcept;
    int numPending() const noexcept { return numPendingEvents; }

    /** Samples rendered since construction (the clock events are scheduled on). */
    std::uint64_t currentSample() const noexcept { return now; }

    float gain = 0.35f; // master level of the mix

    /**
        How much of the notes' intonationCents is heard: 0 = as tuned, 1 = pure.
        The notes that are sounding glide to a new value (in kGlideSeconds from
        one end to the other), so the two can be compared on a held chord.
    */
    float intonation = 0.0f;
    static constexpr double kGlideSeconds = 0.12;

private:
    struct Voice
    {
        Instrument instrument = Instrument::piano;
        PluckedString string;
        PianoTone piano;
        DrumVoice drum;
        std::int64_t samplesToRelease = -1; // -1 = no scheduled release
        std::uint64_t startedAt = 0;
        double intonationCents = 0.0, startedCents = 0.0; // the whole intonation; the part it was started with
        bool isActive() const noexcept
        {
            switch (instrument)
            {
                case Instrument::guitar: return string.isActive();
                case Instrument::drum:   return drum.isActive();
                case Instrument::piano:  break;
            }
            return piano.isActive();
        }
        void retune (double cents) noexcept; // `cents` above the pitch of the tuning
        void release() noexcept
        {
            switch (instrument)
            {
                case Instrument::guitar: string.release(); break;
                case Instrument::drum:   drum.release(); break;
                case Instrument::piano:  piano.release(); break;
            }
        }
        float next() noexcept
        {
            switch (instrument)
            {
                case Instrument::guitar: return string.next();
                case Instrument::drum:   return drum.next();
                case Instrument::piano:  break;
            }
            return piano.next();
        }
    };

    struct Pending
    {
        NoteEvent event;
        std::uint64_t due = 0; // absolute sample time
    };

    void startVoice (const NoteEvent& e) noexcept;
    void glide (int numSamples) noexcept;

    // Allocated once, by the constructor: together they are too large for a stack (1 MB on Windows).
    std::vector<Voice> voices;
    std::vector<Pending> pending;
    int numPendingEvents = 0;
    double sampleRate = 48000.0;
    double heardIntonation = 0.0; // follows `intonation`
    std::uint64_t now = 0;
    std::uint32_t seed = 0x9e3779b9u;
};

} // namespace mbox::sound
