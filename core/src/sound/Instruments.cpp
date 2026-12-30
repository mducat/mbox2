#include "mbox/sound/Instruments.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

namespace mbox::sound
{

namespace
{
    constexpr double kTwoPi = 2.0 * std::numbers::pi;
    constexpr float kNoiseFloor = 1.0e-6f; // - 120 dB

    std::uint32_t nextRandom (std::uint32_t& state) noexcept
    {
        state = state * 1664525u + 1013904223u;
        return state;
    }

    /** Uniform noise in [-1, 1). */
    float noiseSample (std::uint32_t& state) noexcept
    {
        return static_cast<float> (nextRandom (state) >> 8) * (2.0f / 16777216.0f) - 1.0f;
    }

    /** Per-sample gain making a signal fall by 60 dB in t60 seconds. */
    double decayPerSample (double t60, double sampleRate) noexcept
    {
        return std::pow (10.0, -3.0 / (std::max (t60, 1.0e-3) * sampleRate));
    }

    /**
        Small irregularities from one partial to the next, in [-1, 1): always the
        same for a given note, as they belong to the instrument, not to the player.
    */
    class Grain
    {
    public:
        explicit Grain (double f0) noexcept : state (static_cast<std::uint32_t> (std::lround (12.0 * std::log2 (f0))) * 2654435761u) { nextRandom (state); }
        double next() noexcept { return noiseSample (state); }

    private:
        std::uint32_t state;
    };

    struct Resonance
    {
        double frequency, q, gain;
    };

    /**
        Response at f of resonances in parallel, over a direct path. The phase is
        that of their sum, but the level adds their powers: a sum would cancel
        out some notes entirely, when a real body radiates in all directions.
    */
    template <std::size_t N>
    std::complex<double> respond (const std::array<Resonance, N>& resonances, double direct, double f) noexcept
    {
        std::complex<double> sum { direct, 0.0 };
        double power = direct * direct;
        for (const auto& r : resonances)
        {
            const double x = f / r.frequency;
            const std::complex<double> width { 0.0, x / r.q };
            const auto part = r.gain * width / (1.0 - x * x + width);
            sum += part;
            power += std::norm (part);
        }
        return std::polar (std::sqrt (power), std::arg (sum));
    }

    // Guitar body: the air in the box (~ 100 Hz), the top plate (~ 200 Hz), then ever closer plate modes that fade out.
    constexpr std::array<Resonance, 14> kGuitarBody { {
        { 101.0, 9.0, 0.9 },   { 198.0, 10.0, 1.1 },  { 247.0, 14.0, -0.6 },  { 388.0, 14.0, 0.8 },   { 436.0, 18.0, -0.6 },
        { 552.0, 16.0, 0.7 },  { 688.0, 18.0, -0.6 }, { 845.0, 16.0, 0.55 },  { 1040.0, 16.0, -0.5 }, { 1290.0, 14.0, 0.45 },
        { 1610.0, 12.0, -0.4 }, { 2050.0, 10.0, 0.4 }, { 2700.0, 8.0, -0.35 }, { 3600.0, 6.0, 0.3 },
    } };

    // Piano soundboard: many broad modes, hence smaller irregularities than a guitar.
    constexpr std::array<Resonance, 12> kSoundboard { {
        { 68.0, 6.0, 0.5 },   { 112.0, 7.0, 0.5 },  { 163.0, 8.0, -0.45 }, { 224.0, 8.0, 0.4 },    { 305.0, 9.0, -0.4 },  { 410.0, 9.0, 0.35 },
        { 545.0, 9.0, -0.35 }, { 720.0, 8.0, 0.3 },  { 960.0, 8.0, -0.3 },  { 1300.0, 7.0, 0.3 },  { 1800.0, 6.0, -0.25 }, { 2500.0, 5.0, 0.25 },
    } };
} // namespace

//==============================================================================
// ModalBank
//==============================================================================

void ModalBank::clear (double newSampleRate) noexcept
{
    sampleRate = newSampleRate;
    ratio = 1.0;
    count = 0;
    untilCull = kCullInterval;
    re.fill (0.0f);
    im.fill (0.0f);
    rotRe.fill (0.0f);
    rotIm.fill (0.0f);
}

void ModalBank::updateCoefficients (int index) noexcept
{
    const auto i = static_cast<std::size_t> (index);
    const auto& m = modes[i];
    const double w = m.tunable ? std::min (m.w * ratio, 0.98 * std::numbers::pi) : m.w;
    const double r = std::exp (m.logDecay);
    rotRe[i] = static_cast<float> (r * std::cos (w));
    rotIm[i] = static_cast<float> (r * std::sin (w));
}

void ModalBank::add (double frequencyHz, double amplitude, double t60, double phase, bool tunable) noexcept
{
    if (count >= kMaxModes || frequencyHz >= 0.45 * sampleRate)
        return;
    const auto i = static_cast<std::size_t> (count);
    modes[i] = { kTwoPi * frequencyHz / sampleRate, std::log (decayPerSample (t60, sampleRate)), static_cast<float> (std::abs (amplitude)), tunable };
    re[i] = static_cast<float> (amplitude * std::cos (phase));
    im[i] = static_cast<float> (amplitude * std::sin (phase));
    updateCoefficients (count++);
}

void ModalBank::scale (double gain) noexcept
{
    const auto g = static_cast<float> (gain);
    for (std::size_t i = 0; i < static_cast<std::size_t> (count); ++i)
    {
        re[i] *= g;
        im[i] *= g;
        modes[i].level *= std::abs (g);
    }
}

void ModalBank::damp (double t60) noexcept
{
    for (int k = 0; k < count; ++k)
    {
        auto& m = modes[static_cast<std::size_t> (k)];
        const double f = m.w * sampleRate / kTwoPi;
        m.logDecay = std::min (m.logDecay, std::log (decayPerSample (t60 / (1.0 + f / 2500.0), sampleRate)));
        updateCoefficients (k);
    }
}

void ModalBank::retune (double newRatio) noexcept
{
    ratio = newRatio;
    for (int k = 0; k < count; ++k)
        if (modes[static_cast<std::size_t> (k)].tunable)
            updateCoefficients (k);
}

void ModalBank::cull() noexcept
{
    constexpr float kInaudible = 2.0e-5f; // - 94 dB
    int kept = 0;
    for (int k = 0; k < count; ++k)
    {
        const auto from = static_cast<std::size_t> (k), to = static_cast<std::size_t> (kept);
        modes[from].level *= static_cast<float> (std::exp (kCullInterval * modes[from].logDecay));
        if (modes[from].level < kInaudible)
            continue;
        modes[to] = modes[from];
        re[to] = re[from];
        im[to] = im[from];
        rotRe[to] = rotRe[from];
        rotIm[to] = rotIm[from];
        ++kept;
    }
    for (auto i = static_cast<std::size_t> (kept); i < static_cast<std::size_t> (count); ++i)
        re[i] = im[i] = rotRe[i] = rotIm[i] = 0.0f; // the last group of lanes is computed whole
    count = kept;
}

float ModalBank::next() noexcept
{
    std::array<float, kLanes> sums {};
    for (int k = 0; k < count; k += kLanes)
    {
        // Through local copies, so that the compiler sees nothing overlaps and computes the lanes together.
        std::array<float, kLanes> x, y, c, s;
        std::copy_n (re.data() + k, kLanes, x.data());
        std::copy_n (im.data() + k, kLanes, y.data());
        std::copy_n (rotRe.data() + k, kLanes, c.data());
        std::copy_n (rotIm.data() + k, kLanes, s.data());
        std::array<float, kLanes> nextRe, nextIm;
        for (std::size_t j = 0; j < kLanes; ++j)
        {
            nextRe[j] = x[j] * c[j] - y[j] * s[j];
            nextIm[j] = x[j] * s[j] + y[j] * c[j];
            sums[j] += y[j];
        }
        std::copy_n (nextRe.data(), kLanes, re.data() + k);
        std::copy_n (nextIm.data(), kLanes, im.data() + k);
    }
    if (--untilCull <= 0)
    {
        untilCull = kCullInterval;
        cull();
    }

    float sum = 0.0f;
    for (const float v : sums)
        sum += v;
    return sum;
}

//==============================================================================
// PluckedString
//==============================================================================

double PluckedString::stringLevel (int n, double partialHz, double velocity, double pickPosition) noexcept
{
    // Force on the bridge: 1/n and a comb set by the plucking point, dulled by the flesh of the finger.
    const double comb = std::sin (std::numbers::pi * n * pickPosition);
    const double softness = 1500.0 + 3000.0 * velocity; // a harder pluck is brighter
    return (comb + std::copysign (0.06, comb)) / n / (1.0 + std::pow (partialHz / softness, 2.0));
}

void PluckedString::start (double frequencyHz, double sr, float velocity, std::uint32_t noiseSeed)
{
    const double f0 = std::clamp (frequencyHz, 20.0, 0.25 * sr);
    const double v = std::clamp (velocity, 0.05f, 1.0f);
    noise = noiseSeed | 1u;
    nextRandom (noise);
    Grain grain (f0);
    bank.clear (sr);

    // The hand never plucks twice at the same place.
    const double pick = kPickPosition + 0.035 * noiseSample (noise);
    const double maxFreq = std::min (0.42 * sr, 9000.0);

    double power = 0.0;
    for (int n = 1; n <= kMaxPartials; ++n)
    {
        const double fn = PianoTone::partialFrequency (f0, n, kInharmonicity);
        if (fn > maxFreq)
            break;

        const auto body = respond (kGuitarBody, 0.5, fn) / std::sqrt (1.0 + std::pow (120.0 / fn, 4.0));
        const double a = stringLevel (n, fn, v, pick) * std::abs (body) * (1.0 + 0.25 * grain.next());
        const double phase = std::arg (body);

        // Losses grow with the frequency (air, then the string itself).
        const double khz = fn / 1000.0;
        const double losses = 0.13 + 0.13 * std::pow (f0 / 330.0, 1.2) + 0.09 * khz + 0.08 * khz * khz;
        const double t60 = (1.0 + 0.2 * grain.next()) / losses;

        // The string swings across and along the top: two decays, a hair apart in pitch.
        bank.add (fn, 0.72 * a, 0.75 * t60, phase);
        bank.add (fn * std::exp2 ((0.45 + 0.35 * grain.next()) / 1200.0), 0.28 * a, 1.5 * t60, phase);
        power += 0.5 * a * a;
    }

    const double level = 0.25 * v;
    bank.scale (level / std::sqrt (std::max (power, 1.0e-12)));

    // The body answers the pluck itself: a short, dull knock.
    for (std::size_t i = 0; i < 6; ++i)
    {
        const auto& r = kGuitarBody[i];
        bank.add (r.frequency, 0.16 * level * r.gain, 0.16 * std::sqrt (100.0 / r.frequency) + 0.02, 0.0, false);
    }

    scrapeLevel = static_cast<float> (0.05 * v);
    scrapeDecay = static_cast<float> (decayPerSample (0.022, sr));
    scrapeCoef = static_cast<float> (2.0 * std::sin (std::numbers::pi * std::min (1800.0, 0.15 * sr) / sr));
    scrapeLow = scrapeBand = 0.0f;

    attack = 0.0f;
    attackStep = static_cast<float> (1.0 / ((0.0032 - 0.0018 * v) * sr));
}

void PluckedString::release() noexcept
{
    bank.damp (0.2);
}

void PluckedString::retune (double ratio) noexcept
{
    if (ratio > 0.0)
        bank.retune (ratio);
}

float PluckedString::next() noexcept
{
    if (! isActive())
        return 0.0f;

    // State-variable band-pass around the brightness of a fingertip (stopped before it reaches slow denormal numbers).
    if (scrapeLevel > kNoiseFloor)
    {
        scrapeLow += scrapeCoef * scrapeBand;
        scrapeBand += scrapeCoef * (noiseSample (noise) * scrapeLevel - scrapeLow - 1.2f * scrapeBand);
        scrapeLevel *= scrapeDecay;
    }
    else
    {
        scrapeBand = 0.0f;
    }

    if (attack < 1.0f)
        attack = std::min (1.0f, attack + attackStep);
    return (bank.next() + scrapeBand) * attack * (2.0f - attack);
}

//==============================================================================
// PianoTone
//==============================================================================

double PianoTone::partialFrequency (double f0, int n, double inharmonicity) noexcept
{
    // Stiff string partials, scaled so the fundamental stays exactly at f0 (exact N-TET tuning).
    const double nn = static_cast<double> (n);
    return nn * f0 * std::sqrt ((1.0 + inharmonicity * nn * nn) / (1.0 + inharmonicity));
}

double PianoTone::inharmonicityFor (double f0) noexcept
{
    return std::clamp (3.0e-4 * std::pow (f0 / 261.63, 1.5), 5.0e-5, 0.02);
}

double PianoTone::stringLevel (int n, double partialHz, double f0, double velocity) noexcept
{
    constexpr double kHammerPos = 1.0 / 7.6; // striking point along the string
    const double comb = std::sin (std::numbers::pi * n * kHammerPos);
    const double felt = (1500.0 + 3800.0 * velocity) * std::pow (f0 / 261.63, -0.2); // softer = duller; the low strings, longer, keep more partials
    return (comb + std::copysign (0.08, comb)) / n / (1.0 + std::pow (partialHz / felt, 2.0));
}

void PianoTone::start (double frequencyHz, double sr, float velocity, std::uint32_t noiseSeed)
{
    const double f0 = std::clamp (frequencyHz, 20.0, sr * 0.42);
    const double v = std::clamp (velocity, 0.05f, 1.0f);
    noise = noiseSeed | 1u;
    Grain grain (f0);
    bank.clear (sr);

    const double B = inharmonicityFor (f0);
    const double maxFreq = std::min (0.42 * sr, 10000.0);
    const int threeStrings = f0 < 180.0 ? 0 : 16; // partials that get the third string: higher up it would not be heard

    double power = 0.0;
    for (int n = 1; n <= kMaxPartials; ++n)
    {
        const double fn = partialFrequency (f0, n, B);
        if (n > 1 && fn > maxFreq)
            break;

        // The soundboard does not carry the lowest bass, and is irregular above.
        const auto board = respond (kSoundboard, 0.8, fn) / std::sqrt (1.0 + std::pow (95.0 / fn, 4.0));
        const double a = stringLevel (n, fn, f0, v) * std::abs (board) * (1.0 + 0.3 * grain.next());
        if (n > 8 && std::abs (a) < 1.0e-5)
            break;
        const double phase = std::arg (board);

        const double khz = fn / 1000.0;
        const double losses = 0.06 + 0.08 * std::pow (f0 / 261.63, 1.35) + 0.12 * khz + 0.02 * khz * khz;
        const double t60 = (1.0 + 0.3 * grain.next()) / losses;

        // The strings of a note first move together (loud, short), then apart (soft, long), a fraction of a cent from each other.
        const double spread = std::exp2 ((0.35 + 0.25 * grain.next()) / 1200.0);
        bank.add (fn, 0.7 * a, 0.7 * t60, phase);
        bank.add (fn * spread, 0.2 * a, 1.7 * t60, phase);
        if (n <= threeStrings)
            bank.add (fn / spread, 0.1 * a, 1.9 * t60, phase);
        power += 0.5 * a * a;
    }

    const double level = 0.3 * std::pow (v, 1.4);
    bank.scale (level / std::sqrt (std::max (power, 1.0e-12)));

    // The hammer also shakes the soundboard and the frame: the wooden start of the note.
    for (std::size_t i = 0; i < 9; ++i)
    {
        const auto& r = kSoundboard[i];
        bank.add (r.frequency, 0.17 * level * v * r.gain, 0.05 + 9.0 / (r.frequency + 40.0), 0.0, false);
    }

    thumpLevel = static_cast<float> (0.1 * v * v);
    thumpDecay = static_cast<float> (decayPerSample (0.035, sr));
    thumpCoef = static_cast<float> (1.0 - std::exp (-kTwoPi * std::min (2000.0, 2.0 * f0 + 600.0) / sr));
    thumpState = 0.0f;

    // Contact of the hammer: longer in the bass and when played softly.
    const double contact = std::clamp (0.0030 * std::pow (f0 / 110.0, -0.4), 0.0009, 0.004) * (1.25 - 0.4 * v);
    attack = 0.0f;
    attackStep = static_cast<float> (1.0 / (contact * sr));
    damperSeconds = std::clamp (0.22 * std::pow (f0 / 261.63, -0.5), 0.12, 0.5);
}

void PianoTone::release() noexcept
{
    bank.damp (damperSeconds);
}

void PianoTone::retune (double ratio) noexcept
{
    if (ratio > 0.0)
        bank.retune (ratio);
}

float PianoTone::next() noexcept
{
    if (! isActive())
        return 0.0f;

    if (thumpLevel > kNoiseFloor)
    {
        thumpState += thumpCoef * (noiseSample (noise) * thumpLevel - thumpState);
        thumpLevel *= thumpDecay;
    }
    else
    {
        thumpState = 0.0f;
    }

    if (attack < 1.0f)
        attack = std::min (1.0f, attack + attackStep);
    return bank.next() * attack * (2.0f - attack) + thumpState;
}

//==============================================================================
// Chords
//==============================================================================

std::vector<NoteEvent> chordEvents (std::span<const double> frequenciesHz, Instrument instrument, float velocity,
                                    double startSeconds, double lengthSeconds, double sampleRate, double strumSeconds,
                                    std::span<const double> intonationCents, bool rolled)
{
    const auto samples = [sampleRate] (double seconds) { return static_cast<std::int64_t> (std::llround (seconds * sampleRate)); };
    std::vector<NoteEvent> events;
    for (std::size_t i = 0; i < frequenciesHz.size(); ++i)
    {
        if (! (frequenciesHz[i] > 0.0))
            continue;
        const double offset = instrument == Instrument::guitar || rolled ? strumSeconds * static_cast<double> (i) : 0.0;
        NoteEvent e;
        e.frequencyHz = frequenciesHz[i];
        e.instrument = instrument;
        // Slightly softer upper voices, as when a chord is played by hand.
        e.velocity = std::clamp (velocity * (1.0f - 0.04f * static_cast<float> (i)), 0.0f, 1.0f);
        e.startSample = samples (std::max (0.0, startSeconds + offset));
        e.lengthSamples = lengthSeconds > 0.0 ? samples (std::max (0.05, lengthSeconds - offset)) : 0;
        if (i < intonationCents.size())
            e.intonationCents = intonationCents[i];
        events.push_back (e);
    }
    return events;
}

void applyIntonation (std::vector<NoteEvent>& events, double amount)
{
    for (auto& e : events)
    {
        e.frequencyHz *= std::exp2 (amount * e.intonationCents / 1200.0);
        e.intonationCents = 0.0;
    }
}

//==============================================================================
// VoicePool
//==============================================================================

VoicePool::VoicePool() : voices (kNumVoices), pending (kMaxPending) {}

void VoicePool::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    numPendingEvents = 0;
    heardIntonation = intonation;
    for (auto& v : voices)
        v = {};
}

bool VoicePool::queue (const NoteEvent& event) noexcept
{
    if (numPendingEvents >= kMaxPending || (event.instrument != Instrument::drum && ! (event.frequencyHz > 0.0)))
        return false;
    pending[static_cast<std::size_t> (numPendingEvents++)] = { event, now + static_cast<std::uint64_t> (std::max<std::int64_t> (0, event.startSample)) };
    return true;
}

void VoicePool::stopAll() noexcept
{
    numPendingEvents = 0;
    for (auto& v : voices)
        if (v.isActive())
            v.release();
}

int VoicePool::numActiveVoices() const noexcept
{
    return static_cast<int> (std::count_if (voices.begin(), voices.end(), [] (const Voice& v) { return v.isActive(); }));
}

void VoicePool::startVoice (const NoteEvent& e) noexcept
{
    Voice* chosen = nullptr;
    for (auto& v : voices)
        if (! v.isActive())
        {
            chosen = &v;
            break;
        }

    if (chosen == nullptr) // steal the oldest note
        chosen = &*std::min_element (voices.begin(), voices.end(),
                                     [] (const Voice& a, const Voice& b) { return a.startedAt < b.startedAt; });

    // An open hi-hat is choked by the next closed one, as on a real kit.
    if (e.instrument == Instrument::drum && e.drum == Drum::closedHat)
        for (auto& v : voices)
            if (v.instrument == Instrument::drum && v.isActive() && v.drum.kind() == Drum::openHat)
                v.release();

    chosen->instrument = e.instrument;
    chosen->intonationCents = e.intonationCents;
    chosen->startedCents = heardIntonation * e.intonationCents;
    const double hz = e.frequencyHz * std::exp2 (chosen->startedCents / 1200.0);
    if (e.instrument == Instrument::drum)
        chosen->drum.start (e.drum, sampleRate, e.velocity, nextRandom (seed));
    else if (e.instrument == Instrument::guitar)
        chosen->string.start (hz, sampleRate, e.velocity, nextRandom (seed));
    else
        chosen->piano.start (hz, sampleRate, e.velocity, nextRandom (seed));
    chosen->samplesToRelease = e.lengthSamples > 0 ? e.lengthSamples : -1;
    chosen->startedAt = now;
}

void VoicePool::Voice::retune (double cents) noexcept
{
    const double ratio = std::exp2 ((cents - startedCents) / 1200.0);
    if (instrument == Instrument::guitar)
        string.retune (ratio);
    else if (instrument == Instrument::piano)
        piano.retune (ratio);
}

void VoicePool::glide (int numSamples) noexcept
{
    const double step = numSamples / (kGlideSeconds * sampleRate);
    const double left = intonation - heardIntonation;
    heardIntonation = std::abs (left) <= step ? intonation : heardIntonation + std::copysign (step, left);
    for (auto& v : voices)
        if (v.isActive() && v.intonationCents != 0.0)
            v.retune (heardIntonation * v.intonationCents);
}

void VoicePool::render (float* out, int numSamples) noexcept
{
    int pos = 0;
    while (pos < numSamples)
    {
        // Start every event due now, then render up to the next due event (or the block end).
        std::uint64_t nextDue = now + static_cast<std::uint64_t> (numSamples - pos);
        for (int i = 0; i < numPendingEvents;)
        {
            auto& p = pending[static_cast<std::size_t> (i)];
            if (p.due <= now)
            {
                startVoice (p.event);
                p = pending[static_cast<std::size_t> (--numPendingEvents)];
                continue;
            }
            nextDue = std::min (nextDue, p.due);
            ++i;
        }

        int count = static_cast<int> (nextDue - now);
        if (heardIntonation != intonation)
        {
            constexpr int kGlideStep = 32;
            count = std::min (count, kGlideStep);
            glide (count);
        }
        for (auto& v : voices)
        {
            if (! v.isActive())
                continue;
            for (int j = 0; j < count; ++j)
            {
                if (v.samplesToRelease > 0 && --v.samplesToRelease == 0)
                    v.release();
                out[pos + j] += gain * v.next();
            }
        }

        pos += count;
        now += static_cast<std::uint64_t> (count);
    }
}

} // namespace mbox::sound
