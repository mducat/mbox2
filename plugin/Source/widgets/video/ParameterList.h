#pragma once

#include <mbox/video/Parameters.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox
{

/**
    A row per parameter: its name, then a slider with its value, or a list when
    its values have names. A double click on a slider puts the usual value back.
    Values have no unit: they are shown in percent, of what the slider allows or,
    for those that multiply, of the usual value.
*/
class ParameterList final : public juce::Component
{
public:
    static constexpr int kRowHeight = 26, kLabelWidth = 84;

    ParameterList() = default;

    /** Title written above the parameters from this rank on. */
    struct Heading
    {
        std::size_t from;
        juce::String text;
    };

    void setParameters (const std::vector<video::Parameter>&, std::vector<Heading> = {});

    /** Without calling onChange. Those missing take their usual value. */
    void setValues (const video::Values&);
    video::Values getValues() const;

    std::function<void()> onChange;

    int heightNeeded() const;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        juce::Label label;
        std::unique_ptr<juce::Slider> slider; // one or the other
        std::unique_ptr<juce::ComboBox> box;
    };

    std::vector<video::Parameter> parameters;
    std::vector<Heading> headings;
    std::vector<std::unique_ptr<Row>> rows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParameterList)
};

} // namespace mbox
