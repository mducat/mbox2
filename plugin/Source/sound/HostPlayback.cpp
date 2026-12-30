#include "HostPlayback.h"

#include "../state/CompositionPerformance.h"
#include "../state/RhythmPerformance.h"
#include "../widgets/SoundSupport.h"

#include <algorithm>
#include <cmath>

namespace mbox::sound
{

namespace
{
    std::vector<SequenceEvent> toSequenceEvents (const CompositionPerformance& performance, const theory::Tuning& tuning, Instrument chosen)
    {
        // Written at one quarter note per second (no step, no tempo) and one sample per microsecond, then only the strums are kept in time.
        constexpr double rate = 1.0e6;
        std::vector<SequenceEvent> events;
        CompositionPerformance single;
        for (const auto& e : performance.events)
        {
            single.events.assign (1, e);
            single.events.front().start = 0.0;
            for (const auto& note : toNoteEvents (single, tuning, chosen, rate))
            {
                SequenceEvent out;
                out.start = e.start;
                out.length = e.drum ? 0.0 : e.length;
                out.delaySeconds = static_cast<double> (note.startSample) / rate;
                out.note = note;
                events.push_back (out);
            }
        }
        return events;
    }
} // namespace

HostPlayback::HostPlayback (AppState& s, const juce::Value& choice) : state (s)
{
    soundChoice.referTo (choice);
    soundChoice.addListener (this);
    state.addListener (this);
    triggerAsyncUpdate();
}

HostPlayback::~HostPlayback()
{
    state.removeListener (this);
    soundChoice.removeListener (this);
    cancelPendingUpdate();
}

//==============================================================================
// Audio thread
//==============================================================================

void HostPlayback::process (juce::AudioPlayHead* playHead, int numSamples, double sampleRate, InstrumentPlayer& player)
{
    TransportBlock block;
    if (playHead != nullptr)
        if (const auto info = playHead->getPosition())
        {
            if (const auto bpm = info->getBpm(); bpm && *bpm > 0.0)
                lastBpm = *bpm;
            block.bpm = lastBpm;

            auto quarter = info->getPpqPosition();
            if (! quarter)
                if (const auto seconds = info->getTimeInSeconds())
                    quarter = *seconds * lastBpm / 60.0; // right as long as the tempo is constant
            block.playing = info->getIsPlaying() && quarter.hasValue();
            block.position = quarter.orFallback (0.0);

            if (const auto loop = info->getLoopPoints(); loop && info->getIsLooping() && loop->ppqEnd > loop->ppqStart)
            {
                block.looping = true;
                block.loopStart = loop->ppqStart;
                block.loopEnd = loop->ppqEnd;
            }

            if (info->getBpm() && quarter)
            {
                hostBpm.store (lastBpm, std::memory_order_relaxed);
                hostPosition.store (block.position, std::memory_order_relaxed);
                hostBarStart.store (info->getPpqPositionOfLastBarStart().orFallback (block.position), std::memory_order_relaxed);
                hostPlaying.store (block.playing, std::memory_order_relaxed);
                hostSeen.store (juce::jmax<juce::uint32> (1, juce::Time::getMillisecondCounter()), std::memory_order_release);
            }
        }

    const juce::SpinLock::ScopedTryLockType lock (programLock);
    const bool active = lock.isLocked() ? program.active : wasActive;
    if (! active)
    {
        if (wasActive && follower.isRunning())
            player.cut();
        follower.reset();
        wasActive = false;
        return;
    }

    wasActive = true;
    follower.process (block, lock.isLocked() ? &program.sequence : nullptr, sampleRate, numSamples,
                      [&] { player.cut(); },
                      [&] (const NoteEvent& note) { player.playInBlock (note); });
}

//==============================================================================
// Message thread
//==============================================================================

void HostPlayback::appStateChanged (AppState&, int changes)
{
    constexpr int heard = AppState::tuningChanged | AppState::keyChanged | AppState::progressionChanged | AppState::linesChanged
                        | AppState::meterChanged | AppState::accompanimentChanged | AppState::formChanged | AppState::rhythmChanged
                        | AppState::hostSyncChanged | AppState::intonationChanged
                        | AppState::tempoChanged; // the speed of the tremolos
    const auto& sync = state.getHostSync();
    const bool selectionHeard = sync.source == HostSync::Source::rhythm && ! sync.rhythmFollowsChords;
    if ((changes & heard) != 0 || (selectionHeard && (changes & AppState::selectionChanged) != 0))
        triggerAsyncUpdate();
}

void HostPlayback::handleAsyncUpdate()
{
    const auto& sync = state.getHostSync();
    Program next;
    next.active = sync.source != HostSync::Source::off;
    steps.clear();

    if (sync.source == HostSync::Source::composition)
    {
        const auto performance = performComposition (state);
        for (const auto& s : performance.steps)
            steps.push_back ({ s.chord, s.end });
        next.sequence.length = performance.quarters();
        next.sequence.loop = sync.loop;
        const int choice = soundChoice.getValue();
        next.sequence.events = toSequenceEvents (performance, state.getTuning(), choice == soundGuitar ? Instrument::guitar : Instrument::piano);
        next.sequence.sort();
    }
    else if (sync.source == HostSync::Source::rhythm)
    {
        next.sequence = performRhythmLoop (state, sync.rhythmFollowsChords);
    }
    next.sequence.origin = sync.origin;
    if (static_cast<int> (soundChoice.getValue()) == soundMuted)
        next.sequence.events.clear();

    outlineActive = next.active;
    outline.length = next.sequence.length;
    outline.origin = next.sequence.origin;
    outline.loop = next.sequence.loop;

    {
        const juce::SpinLock::ScopedLockType lock (programLock);
        std::swap (program, next);
    }
    // The previous notes are freed here, not on the audio thread.
}

HostPlayback::Status HostPlayback::getStatus() const noexcept
{
    Status s;
    const auto seen = hostSeen.load (std::memory_order_acquire);
    if (seen == 0 || juce::Time::getMillisecondCounter() - seen > 1000)
        return s; // no DAW, or it stopped running the plugin
    s.available = true;
    s.playing = hostPlaying.load (std::memory_order_relaxed);
    s.bpm = hostBpm.load (std::memory_order_relaxed);
    s.position = hostPosition.load (std::memory_order_relaxed);
    s.barStart = hostBarStart.load (std::memory_order_relaxed);
    return s;
}

double HostPlayback::getLocalPosition() const noexcept
{
    const auto status = getStatus();
    return outlineActive && status.playing ? outline.localPosition (status.position) : -1.0;
}

int HostPlayback::getPlayingChord() const noexcept
{
    const double position = getLocalPosition();
    if (position < 0.0)
        return -1;
    const auto it = std::upper_bound (steps.begin(), steps.end(), position, [] (double p, const Step& s) { return p < s.end; });
    return it != steps.end() ? it->chord : -1;
}

} // namespace mbox::sound
