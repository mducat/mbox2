#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox::composition
{

/**
    Explains the Schenkerian reduction of the composition (built by
    CompositionWidget from theory::analyseSchenker): a summary line in the
    header, then one entry per finding (Urlinie, Bassbrechung, initial
    ascent, linear progressions, ornaments, remarks) and a legend. Clicking
    an entry that belongs to a chord calls onChordClicked.
*/
class SchenkerPanel final : public juce::Component
{
public:
    struct Entry
    {
        juce::String title;  // bold, coloured
        juce::String detail; // after the title
        juce::String body;   // smaller, dimmed, under it (may be empty)
        juce::Colour colour;
        int chord = -1;      // chord to select on click, -1 for none
    };

    SchenkerPanel();
    ~SchenkerPanel() override;

    void setContent (juce::String summary, juce::Colour summaryColour, std::vector<Entry> entries);

    std::function<void (int chord)> onChordClicked;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class List;

    juce::String summary;
    juce::Colour summaryColour;
    std::vector<Entry> entries;
    juce::Viewport viewport;
    std::unique_ptr<List> list;
};

} // namespace mbox::composition
