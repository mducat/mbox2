#include "ParameterList.h"

#include "../Widget.h"

namespace mbox
{

namespace
{
    constexpr int kHeadingHeight = 24;
}

void ParameterList::setParameters (const std::vector<video::Parameter>& list, std::vector<Heading> titles)
{
    rows.clear();
    parameters = list;
    headings = std::move (titles);
    for (const auto& p : parameters)
    {
        auto row = std::make_unique<Row>();
        const auto tip = juce::String::fromUTF8 (p.tip);
        row->label.setText (juce::String::fromUTF8 (p.name), juce::dontSendNotification);
        row->label.setFont (juce::FontOptions (12.0f));
        row->label.setColour (juce::Label::textColourId, colours::textDim);
        row->label.setMinimumHorizontalScale (0.7f);
        row->label.setTooltip (tip);
        addAndMakeVisible (row->label);
        const auto changed = [this] { if (onChange) onChange(); };
        if (! p.choices.empty())
        {
            row->box = std::make_unique<juce::ComboBox>();
            for (int i = 0; i < static_cast<int> (p.choices.size()); ++i)
                row->box->addItem (juce::String::fromUTF8 (p.choices[static_cast<std::size_t> (i)]), i + 1);
            row->box->setTooltip (tip);
            row->box->onChange = changed;
            addAndMakeVisible (*row->box);
        }
        else
        {
            row->slider = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
            auto& s = *row->slider;
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 20);
            s.setScrollWheelEnabled (false); // the wheel scrolls the list
            if (! p.whole)
            {
                // From -100 to 100 when zero is in the middle; as it is when it multiplies (usually 1); else from 0 to 100.
                const bool centred = p.low == -p.high, factor = p.usual == 1.0f && p.high > 1.0f;
                const double from = centred || factor ? 0.0 : p.low, span = factor ? 1.0 : p.high - from;
                s.textFromValueFunction = [from, span] (double v) { return juce::String (juce::roundToInt (100.0 * (v - from) / span)) + " %"; };
                s.valueFromTextFunction = [from, span] (const juce::String& t) { return from + 0.01 * span * t.getDoubleValue(); };
            }
            s.setRange (p.low, p.high, p.whole ? 1.0 : 0.0);
            s.setDoubleClickReturnValue (true, p.usual);
            s.setTooltip (tip);
            s.onValueChange = changed;
            addAndMakeVisible (s);
        }
        rows.push_back (std::move (row));
    }
    setValues ({});
    resized();
    repaint();
}

void ParameterList::setValues (const video::Values& given)
{
    const auto values = video::completed (parameters, given);
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        if (rows[i]->box != nullptr)
            rows[i]->box->setSelectedId (juce::roundToInt (values[i] - parameters[i].low) + 1, juce::dontSendNotification);
        else
        {
            rows[i]->slider->setValue (values[i], juce::dontSendNotification);
            rows[i]->slider->updateText();
        }
    }
}

video::Values ParameterList::getValues() const
{
    video::Values values;
    for (std::size_t i = 0; i < rows.size(); ++i)
        values.push_back (rows[i]->box != nullptr ? parameters[i].low + static_cast<float> (rows[i]->box->getSelectedId() - 1)
                                                  : static_cast<float> (rows[i]->slider->getValue()));
    return values;
}

int ParameterList::heightNeeded() const
{
    return static_cast<int> (rows.size()) * kRowHeight + static_cast<int> (headings.size()) * kHeadingHeight;
}

void ParameterList::paint (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (colours::text);
    for (std::size_t h = 0; h < headings.size(); ++h)
        g.drawText (headings[h].text, 4, static_cast<int> (headings[h].from) * kRowHeight + static_cast<int> (h) * kHeadingHeight, getWidth() - 4, kHeadingHeight,
                    juce::Justification::centredLeft, true);
}

void ParameterList::resized()
{
    auto area = getLocalBounds();
    std::size_t heading = 0;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        if (heading < headings.size() && headings[heading].from == i)
        {
            area.removeFromTop (kHeadingHeight);
            ++heading;
        }
        auto r = area.removeFromTop (kRowHeight).withTrimmedBottom (3);
        rows[i]->label.setBounds (r.removeFromLeft (kLabelWidth));
        if (rows[i]->box != nullptr)
            rows[i]->box->setBounds (r);
        else
            rows[i]->slider->setBounds (r);
    }
}

} // namespace mbox
