#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <initializer_list>

namespace mbox
{

/**
    Small vector icons of the toolbars and of the tab navigation (no image
    files: drawn as paths in a 24 x 24 box, stroked or filled in the text colour).
*/
enum class Icon
{
    none,
    // transport
    play, stop, loop, sound, sync,
    // writing
    keyboard, modulate, file, trash, backspace, eraser, insert, plus, refresh, detect, midiIn,
    dragOut,
    mirror,
    // chord
    chordNotes, octaveUp, octaveDown, previous, next,
    // display
    form, tension, warning, voiceLeading, analysis, tablature, harmonize, layers, melody, chords,
    // tonal map
    radial, columns, motions, recentre,
    // tab groups
    compose, harmony, scales, analyse, practice
};

/** Draws `icon` centred in `area` (square fit). */
void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float> area, juce::Colour);

/**
    Toolbar button: an icon and, room permitting, a short text. A toggle
    (clickingTogglesState) is drawn filled while on. The full name and
    explanation go in the tooltip, which also shows the text when it is hidden.

    Honours TextButton::buttonOnColourId when set, for a toggle of another colour.
*/
class ToolButton : public juce::Button
{
public:
    ToolButton (Icon, const juce::String& buttonText, bool isToggle = false);

    void setIcon (Icon);
    Icon getIcon() const noexcept { return icon; }

    /** Icon and text, or the icon alone (compact toolbars). */
    void setShowsText (bool);
    bool showsText() const noexcept { return withText; }

    /** Never shows the text (arrows, octave...): the tooltip names the button. */
    void setIconOnly (bool);

    /** Width that fits the icon and, if shown, the text. */
    int getIdealWidth (bool showText) const;

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
    bool withText = true, iconOnly = false;
};

/**
    A titled frame around a group of toolbar controls ("Lecture", "Accord"...):
    a rounded outline with its caption in the top border. It does not take
    mouse clicks; the controls stay children of the widget, placed by layout().
*/
class ToolGroup final : public juce::Component
{
public:
    explicit ToolGroup (const juce::String& caption);

    /** Height of a toolbar row made of groups (caption included). */
    static constexpr int kRowHeight = 38;
    static constexpr int kPadding = 6;
    static constexpr int kGap = 3;

    struct Item
    {
        juce::Component* component;
        int width = 0;   // 0: a ToolButton's ideal width
        int gapBefore = 0;
    };

    /** Width the group needs for these items (texts of ToolButtons shown or not). */
    static int widthFor (std::initializer_list<Item>, bool withTexts);

    /**
        Takes the group's width from the left (or the right) of `row`, places
        the frame and the visible items, and shows or hides the ToolButtons' texts.
        Invisible items take no room.
    */
    void layout (juce::Rectangle<int>& row, std::initializer_list<Item>, bool withTexts = true, bool fromRight = false);

    void paint (juce::Graphics&) override;

private:
    juce::String caption;
};

/** Area of a toolbar row where controls stand (below the groups' captions). */
inline juce::Rectangle<int> toolbarControlsArea (juce::Rectangle<int> row)
{
    return row.withTrimmedTop (11).withTrimmedBottom (2);
}

} // namespace mbox
