#pragma once

#include <mbox/theory/SightReading.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <optional>
#include <vector>

namespace mbox
{

/**
    Staff of the "Lecture" tab: draws a theory::reading::Score on one or more
    systems, as large as the component allows, with a colour for each event,
    the names of the notes, the last wrong key and a cursor for the reading in time.
*/
class ReadingScoreView final : public juce::Component
{
public:
    /** How an event is shown. */
    struct EventLook
    {
        juce::Colour colour;
        std::vector<juce::Colour> noteColours; // overrides `colour` for each note, when not empty
        bool showNames = false;
        juce::String remark; // short text under the staff ("tôt", "tard"), instead of the names
        std::optional<int> wrongKey; // MIDI key struck by mistake, drawn as a small red note
    };

    ReadingScoreView();

    void setScore (theory::reading::Score);
    void setLooks (std::vector<EventLook>);

    /** Event to play now (highlighted), -1 for none. */
    void setCurrentEvent (int);

    /** Position of the playback line in ticks, nullopt to hide it. */
    void setCursor (std::optional<double> tick);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct System
    {
        int firstEvent = 0, endEvent = 0;
        int firstBar = 0, endBar = 0;
        float top = 0.0f; // of its first staff
        float left = 0.0f, notesLeft = 0.0f, right = 0.0f;
        std::vector<float> barLines;
    };

    void updateLayout();
    float headUnits (bool withMeter) const;
    float eventUnits (const theory::reading::Event&) const;
    std::vector<std::pair<int, int>> splitBars (int numSystems) const;
    int stepOf (const theory::SpelledNote&, int staff) const; // 0 = bottom line, 8 = top line
    float yOf (const System&, int staff, int step) const;
    float xOfTick (const System&, double tick) const;

    void drawSystemHead (juce::Graphics&, const System&, bool withMeter) const;
    void drawEvent (juce::Graphics&, const System&, int index) const;
    void drawOtherHandRests (juce::Graphics&, const System&) const;
    void drawBeam (juce::Graphics&, const System&, int first, int last) const;
    void drawLedgerLines (juce::Graphics&, const System&, int staff, int step, float x, float headWidth) const;
    void drawWrongKey (juce::Graphics&, const System&, int index) const;
    bool stemUp (int index) const;
    const EventLook& lookOf (int index) const;

    theory::reading::Score score;
    std::vector<EventLook> looks;
    int current = -1;
    std::optional<double> cursor;

    // Layout: `sp` is the staff space in pixels, the other sizes are in staff spaces.
    float sp = 10.0f;
    std::vector<float> staffOffsets; // top of each staff below the top of its system
    float unitsAbove = 2.5f, systemUnits = 10.0f;
    std::vector<int> lowestStep, highestStep; // heads of each staff
    std::vector<int> lowestInk, highestInk;   // same with the stems and beams
    std::vector<System> systems;
    std::vector<float> eventX; // left edge of the note heads

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReadingScoreView)
};

} // namespace mbox
