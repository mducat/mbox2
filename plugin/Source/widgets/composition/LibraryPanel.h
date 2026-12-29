#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/PieceLibrary.h>
#include <mbox/theory/StylePiece.h>

#include <functional>
#include <optional>
#include <vector>

namespace mbox::composition
{

/**
    A piece of the library written out as a space of the project would hold it:
    key, time signature, chords (voiced like the typed chords), melody and bass
    as lines written by hand, accompaniment, rhythms, in the tuning of `state`.
*/
SpaceContent libraryPieceContent (const AppState& state, const theory::LibraryPiece&);

/**
    Opens a piece in a section of its own, so that nothing already written is
    touched. One step of the history. Returns the id of the section.
*/
int openLibraryPiece (AppState&, const theory::LibraryPiece&);

/**
    "Bibliothèque de morceaux": theory::pieceLibrary() by genre. A click on a
    piece plays it with its melody, bass and drums, a second one stops it;
    "Ouvrir" (or a double click) writes it in a new section of the project.

    At the top, "Générer" invents a small piece in the chosen style
    (theory::generateStylePiece), another one each time, played at once; its
    card works like the others.
*/
class LibraryPanel final : public juce::Component,
                           public juce::SettableTooltipClient,
                           private juce::Timer
{
public:
    explicit LibraryPanel (AppState&);

    void refresh();

    /** Stops the piece being played, if any. */
    void stopPreview();

    /** Called before a piece is played or opened (to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** The piece has just been opened: its section is the current space. */
    std::function<void (const theory::LibraryPiece&)> onOpened;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    struct Card
    {
        const theory::LibraryPiece* piece = nullptr;
        juce::String facts; // "Sol majeur · 3/4 · 16 mesures"
        int titleHeight = 0, descriptionHeight = 0;
        juce::Rectangle<int> bounds, openBounds;
    };

    struct Heading
    {
        juce::String text;
        juce::Colour colour;
        juce::Rectangle<int> bounds;
    };

    void rebuildCards();
    /** Places everything in this width; returns the height. */
    int layout (int width, std::vector<Card>&, std::vector<Heading>&) const;
    int cardAt (juce::Point<int>) const;
    void setHovered (int card, bool onButton);
    /** Invents a piece in the chosen style and plays it. */
    void generate();
    void play (const theory::LibraryPiece&);
    void preview (int card);
    void open (int card);
    void timerCallback() override; // the end of the piece played

    AppState& state;
    std::vector<Card> cards;
    std::vector<Heading> headings;
    int hovered = -1;
    bool openHovered = false;
    const theory::LibraryPiece* heard = nullptr;

    std::optional<theory::LibraryPiece> generated; // its card is the first one
    int generatedCount = 0;

    juce::ComboBox styleBox, genreBox;
    juce::TextButton generateButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryPanel)
};

} // namespace mbox::composition
