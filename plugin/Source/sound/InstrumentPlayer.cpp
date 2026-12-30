#include "InstrumentPlayer.h"

#include <cmath>

namespace mbox::sound
{

void InstrumentPlayer::push (const Command& c)
{
    // Dropped if the FIFO is full (audio not running).
    fifo.write (1).forEach ([&] (int index) { commands[static_cast<std::size_t> (index)] = c; });
}

void InstrumentPlayer::play (double frequencyHz, Instrument instrument, float velocity, double delaySeconds, double lengthSeconds)
{
    if (! enabled.load() || ! (frequencyHz > 0.0))
        return;

    const auto sr = sampleRate.load();
    Command c;
    c.event.frequencyHz = frequencyHz;
    c.event.instrument = instrument;
    c.event.velocity = juce::jlimit (0.0f, 1.0f, velocity);
    c.event.startSample = static_cast<std::int64_t> (std::llround (juce::jmax (0.0, delaySeconds) * sr));
    c.event.lengthSamples = lengthSeconds > 0.0 ? static_cast<std::int64_t> (std::llround (lengthSeconds * sr)) : 0;
    push (c);
}

void InstrumentPlayer::playChord (std::span<const double> frequenciesHz, Instrument instrument, float velocity,
                                  double delaySeconds, double lengthSeconds, double strumSeconds,
                                  std::span<const double> intonationCents, bool rolled)
{
    if (! enabled.load())
        return;

    for (const auto& e : chordEvents (frequenciesHz, instrument, velocity, delaySeconds, lengthSeconds, sampleRate.load(), strumSeconds, intonationCents, rolled))
    {
        Command c;
        c.event = e;
        push (c);
    }
}

void InstrumentPlayer::playAt (double frequencyHz, Instrument instrument, float velocity, std::int64_t atSample, double lengthSeconds)
{
    if (! enabled.load() || ! (frequencyHz > 0.0))
        return;

    Command c;
    c.event.frequencyHz = frequencyHz;
    c.event.instrument = instrument;
    c.event.velocity = juce::jlimit (0.0f, 1.0f, velocity);
    c.event.lengthSamples = lengthSeconds > 0.0 ? static_cast<std::int64_t> (std::llround (lengthSeconds * sampleRate.load())) : 0;
    c.at = juce::jmax<std::int64_t> (0, atSample);
    push (c);
}

void InstrumentPlayer::playDrumAt (Drum drum, float velocity, std::int64_t atSample)
{
    if (! enabled.load())
        return;

    Command c;
    c.event.instrument = Instrument::drum;
    c.event.drum = drum;
    c.event.velocity = juce::jlimit (0.0f, 1.0f, velocity);
    c.at = juce::jmax<std::int64_t> (0, atSample);
    push (c);
}

void InstrumentPlayer::playDrum (Drum drum, float velocity, double delaySeconds)
{
    if (! enabled.load())
        return;

    Command c;
    c.event.instrument = Instrument::drum;
    c.event.drum = drum;
    c.event.velocity = juce::jlimit (0.0f, 1.0f, velocity);
    c.event.startSample = static_cast<std::int64_t> (std::llround (juce::jmax (0.0, delaySeconds) * sampleRate.load()));
    push (c);
}

void InstrumentPlayer::stopAll()
{
    Command c;
    c.stop = true;
    push (c);
}

void InstrumentPlayer::prepare (double newSampleRate)
{
    sampleRate.store (newSampleRate);
    pool.intonation = intonation.load();
    pool.prepare (newSampleRate);
}

void InstrumentPlayer::takeCommands() noexcept
{
    const auto now = position.load();
    fifo.read (fifo.getNumReady()).forEach ([&] (int index)
    {
        const auto& c = commands[static_cast<std::size_t> (index)];
        if (c.stop)
        {
            pool.stopAll();
        }
        else if (c.at >= 0)
        {
            auto e = c.event;
            e.startSample = juce::jmax<std::int64_t> (0, c.at - now);
            pool.queue (e);
        }
        else
        {
            pool.queue (c.event);
        }
    });
}

void InstrumentPlayer::cut() noexcept
{
    takeCommands(); // what the UI asked before is cut too, and never cuts the notes played next
    pool.stopAll();
}

void InstrumentPlayer::playInBlock (const NoteEvent& note) noexcept
{
    if (enabled.load())
        pool.queue (note);
}

void InstrumentPlayer::render (float* mono, int numSamples) noexcept
{
    takeCommands();
    pool.intonation = intonation.load();
    pool.render (mono, numSamples);
    position.store (position.load() + numSamples);
}

} // namespace mbox::sound
