#pragma once

#include "../../state/PracticePiece.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/instrument/Keyboard.h>

#include <functional>
#include <map>
#include <vector>

namespace mbox
{

/** Colours of the two hands, and of what was played. */
namespace practice_colours
{
    inline const juce::Colour right     { 0xff4fc3f7 };
    inline const juce::Colour left      { 0xffffb74d };
    inline const juce::Colour correct   { 0xff66d17a };
    inline const juce::Colour wrong     { 0xffef5350 };

    inline juce::Colour of (theory::practice::Hand hand) { return hand == theory::practice::Hand::right ? right : left; }
}

/**
    A keyboard with the notes of a piece coming down on it as blocks: a block
    reaches the keys when its note is to be struck, and is as long as the note.

    The owner moves the time and says how each note and each key looks.
*/
class FallingNotesView final : public juce::Component
{
public:
    enum class NoteLook { normal, muted, correct, missed };

    FallingNotesView();

    /** `piece` must outlive the view or the next call. */
    void setPiece (const PracticePiece* piece);
    void setTime (double seconds) { time = seconds; }
    double getTime() const noexcept { return time; }
    /** One per note of the piece; empty: all normal. */
    void setLooks (std::vector<NoteLook> newLooks) { looks = std::move (newLooks); }
    void setShowsNames (bool b) { showsNames = b; }
    /** Keys lit now. */
    void setKeyColours (std::map<int, juce::Colour> colours) { keyColours = std::move (colours); }
    /** Keys to strike, outlined. */
    void setKeysToStrike (std::map<int, juce::Colour> keys) { keysToStrike = std::move (keys); }
    /** Name of a key, e.g. "F#". */
    std::function<juce::String (int key)> nameOf;

    /** A glow over a key, with a word above it ("tôt"). */
    void flash (int key, juce::Colour, const juce::String& word = {});
    void clearFlashes() { flashes.clear(); }

    /** A large text over the blocks: count-in, invitation. */
    void setMessage (const juce::String& title, const juce::String& details = {});

    std::function<void (int key)> onKeyClicked;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> keyBounds (int key) const; // x and width; the height of the keyboard
    float keyboardTop() const;
    float yOf (double seconds) const;
    void paintLanes (juce::Graphics&);
    void paintNotes (juce::Graphics&);
    void paintFlashes (juce::Graphics&);
    void paintKeyboard (juce::Graphics&);
    void paintMovingName (juce::Graphics&, const juce::String& name, float height, float maxWidth, juce::Point<float> centre);

    struct Flash
    {
        int key;
        juce::Colour colour;
        juce::String word;
        double startMs;
    };

    const PracticePiece* piece = nullptr;
    std::vector<NoteLook> looks;
    std::map<int, juce::Colour> keyColours, keysToStrike;
    std::vector<Flash> flashes;
    std::map<juce::String, juce::Path> outlines; // of the names, 100 high, around the origin
    juce::String message, messageDetails;
    double time = 0.0;
    double secondsShown = 4.0;
    double longestNote = 0.0;
    bool showsNames = true;
    int first = 48, last = 83;
    instrument::KeyboardLayout layout = instrument::KeyboardLayout::forEqualTemperament (12);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FallingNotesView)
};

/**
    The whole piece in a strip: its bars, its notes coloured by how they were
    played, the time. A click goes to a bar, a drag picks a passage.
*/
class PracticeTimeline final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    void setPiece (const PracticePiece* piece);
    void setTime (double seconds);
    void setLooks (std::vector<FallingNotesView::NoteLook> looks);
    /** Bars [from, to[; from == to: no passage. */
    void setPassage (int from, int to);

    std::function<void (int bar)> onBarClicked;
    std::function<void (int fromBar, int toBar)> onPassageChosen;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    float xOf (double seconds) const;
    int barAt (float x) const;

    const PracticePiece* piece = nullptr;
    std::vector<FallingNotesView::NoteLook> looks;
    double time = 0.0;
    int passageFrom = 0, passageTo = 0;
    int dragFrom = -1, dragTo = -1;
};

} // namespace mbox
