#pragma once

#include "ScoreComponent.h"
#include "../../state/AppState.h"
#include "../Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/notation/ChordSheet.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox::composition
{

/** Draws a page (or a diagram) of mbox::notation; its greys go from `ink` to `paper`. */
void drawSheetItems (juce::Graphics&, const std::vector<notation::SheetItem>&, juce::Colour ink, juce::Colour paper);

/**
    "Doigtés et tablature": how to hold the chords on the guitar (or the bass,
    the ukulele..., in the chosen string tuning), in the current temperament.

    The cards are the playable shapes of the selected chord
    (instrument::frettedShapes), as chord diagrams with the finger of each note
    and its degree in the chord. The one of the tablature is highlighted. A
    click plays a shape and picks it for the tablature
    (ProgressionChord::frets); "Automatique" goes back to the shape chosen by
    the application, in one of two ways (AppState::getShapesFollowNotes): the
    easiest shapes with the smallest hand movement, or the closest ones to the
    notes on the staff. The cards follow the same order.

    "Exporter…" writes the diagrams of the whole piece and its tablature
    (notation::ChordSheet) to a PDF, SVG, PNG or text file, or copies the text.

    The shapes come from the score, which the owner updates first; it then
    calls refresh() when the progression, the selection, the tuning or the
    note naming change.
*/
class ChordShapesPanel final : public juce::Component
{
public:
    ChordShapesPanel (AppState&, const ScoreComponent&);

    void refresh();

    /** Chooses the instrument and its tuning, as the box does. */
    void setInstrument (const instrument::TuningPreset&);

    enum class Format { pdf, svg, png, text };
    void exportSheet (Format);
    juce::PopupMenu exportMenu();

    /** Another instrument or string tuning was chosen: the owner gives it to the score. */
    std::function<void (const instrument::TuningPreset&)> onInstrumentChanged;
    /** Called before a shape is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Result of an export, for the user. */
    std::function<void (const juce::String&)> onNotice;
    /** Tempo written on the sheet, in beats of the time signature. */
    std::function<double()> tempoBpm;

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
        explicit Cards (ChordShapesPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        void setHovered (int);
        ChordShapesPanel& panel;
        int hovered = -1;
    };

    struct Grid
    {
        int columns = 1, cardWidth = 0, cardHeight = 0;
        double stringGap = 0.0;
        juce::Rectangle<int> card (int index) const;
    };

    Grid gridFor (int width) const;
    int selectedChord() const;
    std::vector<std::string> degreesOf (const instrument::FrettingRequest&, const instrument::GuitarVoicing&) const;
    void choose (std::vector<int> frets);
    void play (const instrument::GuitarVoicing&);
    notation::ChordSheet makeSheet (const juce::String& title) const;
    juce::String staffText (const instrument::FrettingRequest&, const instrument::GuitarVoicing&) const;
    void notify (const juce::String&) const;

    AppState& state;
    const ScoreComponent& score;
    std::vector<instrument::FrettedChord> shapes; // of the selected chord
    int current = -1;                             // the one of the tablature

    juce::ComboBox instrumentBox, modeBox;
    ToolButton automaticButton, exportButton;
    Cards cards { *this };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastExport;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordShapesPanel)
};

} // namespace mbox::composition
