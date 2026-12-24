#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/MotifVariations.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Variations du motif": section of the side menu, there while several notes of the
    melody (or of the bass line) are selected (Shift + click, Shift + arrows).
    It lists the classic transformations of the motif, computed by
    theory::motifVariations in the current key and tuning: tonal and real
    inversion, retrograde, retrograde inversion, augmentation, diminution,
    tonal and real sequences, diatonic and real transpositions. The interval
    of the sequences / transpositions, their direction and the number of
    statements of a sequence are chosen above the cards.

    Each card draws the variation as a small piano roll over the motif (in
    grey). A click plays it (with the chords under it when "Avec les accords"
    is ticked), a double click writes it in place of the motif; the buttons
    write the heard variation in place of the motif or right after it.

    Notes are in ticks (eighth notes) from the start of the progression, in
    note numbers of the current tuning; the owner places them on the line.
*/
class MotifVariationsPanel final : public juce::Component
{
public:
    explicit MotifVariationsPanel (AppState&);

    enum class Placement { replace, after };

    /** The selected motif (absolute ticks); `where` names its place ("mesure 2, 4 notes"). */
    void setMotif (theory::Motif motif, bool bass, const juce::String& where);
    const theory::Motif& getMotif() const noexcept { return motif; }
    bool isBass() const noexcept { return bass; }

    /** Recomputes the variations (key or tuning changed). */
    void refresh();

    /** Plays notes (the motif or a variation, absolute ticks), with the chords under them or not. */
    std::function<void (const theory::Motif&, bool withChords)> onPlay;

    /** Writes a variation on the line. */
    std::function<void (const theory::Motif&, Placement)> onInsert;

    /** The "×" button. */
    std::function<void()> onClose;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (MotifVariationsPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        MotifVariationsPanel& panel;
    };

    void layoutCards();
    void play (int index);
    void insert (int index, Placement);
    void setHovered (int index);
    void updateButtons();
    juce::String explanation (int index) const;

    AppState& state;
    theory::Motif motif;
    bool bass = false;
    juce::String where;
    std::vector<theory::MotifVariation> variations;
    std::vector<juce::Rectangle<int>> cardBounds;
    int hovered = -1, chosen = -1;

    juce::ComboBox intervalBox, directionBox, copiesBox;
    juce::Label intervalLabel, copiesLabel;
    juce::TextButton playMotifButton { juce::String::fromUTF8 ("\xe2\x96\xb6 Motif") };
    juce::TextButton replaceButton { juce::String::fromUTF8 ("Remplacer le motif") };
    juce::TextButton afterButton { juce::String::fromUTF8 ("\xc3\x89" "crire apr\xc3\xa8s le motif") };
    juce::ToggleButton withChordsToggle { juce::String::fromUTF8 ("Avec les accords") };
    juce::TextButton closeButton { juce::String::fromUTF8 ("\xc3\x97") };

    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotifVariationsPanel)
};

} // namespace mbox::composition
