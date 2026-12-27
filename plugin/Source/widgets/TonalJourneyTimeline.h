#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Journey.h>

#include <functional>
#include <optional>
#include <vector>

namespace mbox
{

/**
    "Frise": a retraced progression (theory::Journey) read from left to right,
    each chord on the line of its function (T / SD / D) and in its own key.

    Unlike the map, a chord that comes back is drawn again: every arrow joins
    two neighbours, so none crosses another one or passes over a chord. Long
    progressions wrap, preferably after a cadence or where the key changes.

    Above the lines, the keys; below, the famous progressions and ii-Vs. A click
    on one of them, or on a chord, is handed to the owner.
*/
class TonalJourneyTimeline final : public juce::Component
{
public:
    TonalJourneyTimeline();

    std::function<void (int chord)> onChordClicked;
    std::function<void (int first, int last)> onRangeChosen;

    void setJourney (theory::Journey, std::vector<juce::String> symbols);
    /** Chords shown (inclusive), and the current one (-1: none). */
    void setPosition (int first, int last, int current);

    void resized() override;

private:
    class Canvas final : public juce::Component,
                         public juce::SettableTooltipClient
    {
    public:
        explicit Canvas (TonalJourneyTimeline& o) : owner (o) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        TonalJourneyTimeline& owner;
    };

    /** One line of the frieze. */
    struct System
    {
        int first = 0, last = 0;
        float top = 0.0f;
    };

    /** A key above the lines, or a passage below them, on one system. */
    struct Band
    {
        juce::Rectangle<float> bounds;
        int first = 0, last = 0; // the whole passage, even when it wraps
        juce::String text;
        bool isKey = false;
        bool starts = true, ends = true; // false where it wraps
    };

    void rebuild();
    std::vector<System> breakIntoSystems (int perSystem) const;
    void addBands();
    void showCurrent();
    juce::Point<float> centreOf (const System&, int chord) const;
    float laneY (const System&, theory::HarmonicFunction) const;
    int chordAt (juce::Point<float>) const;
    int bandAt (juce::Point<float>) const;
    void paintSystem (juce::Graphics&, const System&) const;
    void paintChord (juce::Graphics&, juce::Point<float> centre, int chord) const;
    float systemHeight() const noexcept;

    theory::Journey journey;
    std::vector<juce::String> symbols;
    int first = 0, last = -1, current = -1;
    int hoveredChord = -1, hoveredBand = -1;

    std::vector<System> systems;
    std::vector<Band> bands;
    float diameter = 48.0f, spacing = 80.0f;

    Canvas canvas { *this };
    juce::Viewport viewport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonalJourneyTimeline)
};

} // namespace mbox
