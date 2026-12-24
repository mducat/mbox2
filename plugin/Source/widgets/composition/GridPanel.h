#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/StyleProgression.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Générer une grille" (section of the side menu): whole chord grids in a
    style (theory::generateStyleProgressions), to start from a complete
    progression instead of one chord at a time.

    Settings above the cards: the style (jazz, pop, modal, baroque), the mode
    (on the tonic of the key chosen in the header), the length, the colour
    (simple, usual, rich: the same skeletons dressed differently) and where to
    write.

    Three grids are shown bar by bar, four bars per line, with their sections
    and what they are made of. A click plays one (a second click stops it), the
    bar heard is lit; a double click or "Écrire" writes it in the composition,
    voiced in the current tuning. On an empty composition, or in place of the
    progression, the mode of the grid becomes the key and its sections (AABA,
    couplet / refrain...) the form.
*/
class GridPanel final : public juce::Component,
                        private juce::Timer
{
public:
    explicit GridPanel (AppState&);

    /** Recomputes the grids (key, tuning, meter, naming or progression changed). */
    void refresh();

    /** Stops the grid being heard, if any. */
    void stopPreview();

    /** Called before the panel plays or writes something (stop the playback). */
    std::function<void()> onWillPlay, onWillWrite;

    /** Length of a quarter note at the current tempo. */
    std::function<double()> secondsPerQuarter;

    /** Called after a grid was written, with a summary for the status line. */
    std::function<void (const juce::String&)> onWritten;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class Place { append = 1, afterSelected, replace };

    struct Proposal
    {
        theory::StyleProgression grid;
        std::vector<std::string> symbols;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (GridPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        GridPanel& panel;
    };

    /** A line of four bars of a card. */
    struct Line
    {
        int firstBar = 0, height = 0;
        juce::String section; // its label, when one starts here
    };

    theory::ProgressionStyle style() const;
    const theory::ScaleType& mode() const;
    void fillModes (const theory::ScaleType& wanted);
    static std::vector<Line> linesOf (const theory::StyleProgression&);
    static juce::String ideasOf (const theory::StyleProgression&);
    static int ideaLines (const theory::StyleProgression&);
    static int cardHeight (const theory::StyleProgression&);
    int insertionIndex() const;
    std::vector<theory::RealisedGridChord> realise (const Proposal&) const;

    void layoutCards();
    void play (int index);
    void write (int index);
    void setHovered (int index);
    void updateButtons();
    void timerCallback() override;

    AppState& state;
    std::vector<Proposal> proposals;
    std::vector<juce::Rectangle<int>> cardBounds;
    juce::Rectangle<int> textArea;
    int hovered = -1, chosen = -1, variantBase = 0;
    const theory::ScaleType* shownKeyType = nullptr;

    int playingCard = -1, playingBar = -1;
    double playStartMs = 0.0, barSeconds = 2.0;

    juce::Label styleLabel, modeLabel, lengthLabel, colourLabel, placeLabel;
    juce::ComboBox styleBox, modeBox, lengthBox, colourBox, placeBox;
    juce::TextButton againButton { juce::String::fromUTF8 ("\xe2\x86\xbb") };
    juce::TextButton writeButton { juce::String::fromUTF8 ("Écrire") };

    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GridPanel)
};

} // namespace mbox::composition
