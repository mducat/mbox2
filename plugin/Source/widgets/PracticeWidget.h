#pragma once

#include "SoundSupport.h"
#include "Widget.h"
#include "practice/FallingNotesView.h"
#include "practice/PiecePicker.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace mbox
{

/**
    Practising a piece on the piano ("Entraînement"): its notes come down as
    blocks on a keyboard, slowed down as wanted, and every key struck on the
    MIDI keyboard (or clicked) is right or wrong at once.

    The piece is the space open in the editor, or one of the library, which is
    then played from here without being added to the project.

    In tempo, a note is right when it is struck close enough to its time, and a
    piece played from its first bar to its last gets an accuracy score
    (theory::practice::Run). "M'attendre" makes the piece wait for the right keys.
*/
class PracticeWidget final : public Widget,
                             private juce::Timer
{
public:
    explicit PracticeWidget (AppState&);
    ~PracticeWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    enum class Mode { stopped, playing, listening };

    /** Something the application plays, in seconds of the piece. */
    struct Sound
    {
        double start = 0.0, length = 0.0;
        double delay = 0.0; // real time, for rolled chords
        std::vector<int> notes;
        std::vector<double> cents;
        float velocity = 0.8f;
        bool strumUp = false;
        std::optional<sound::Instrument> instrument;
        std::optional<sound::Drum> drum;
    };

    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;
    void frame();

    // -- Piece -----------------------------------------------------------------
    void refreshPieceButton();
    void openPicker();
    void closePicker();
    void choosePiece (const juce::String& id);
    void loadPiece();
    double passageStart() const;
    double passageEnd() const;
    bool isWholePiece() const { return passageFrom == passageTo; }
    double beatSeconds() const; // at the tempo of the piece

    // -- Playing ---------------------------------------------------------------
    double speed() const { return speedSlider.getValue() / 100.0; }
    theory::practice::Hands hands() const { return static_cast<theory::practice::Hands> (handsBox.getSelectedId() - 1); }
    void start (Mode);
    void stop();
    void finish();
    void rewind();
    void goToBar (int bar);
    void setSpeed (double percent);
    void moveOn (double nowMs);
    void scheduleSounds();

    void readMidiInput();
    void keyStruck (int key, double timeMs);

    // -- Display ----------------------------------------------------------------
    void refreshControls();
    void refreshLooks();
    void refreshKeys();
    void showInvitation();
    juce::String resultText() const;
    juce::String recordKey() const;

    PracticePiece piece;
    juce::String pieceId; // of the library; empty: the open space
    bool pieceIsStale = true;
    std::map<int, juce::String> keyNames;

    Mode mode = Mode::stopped;
    std::unique_ptr<theory::practice::Run> run; // stays after the end, for the colours
    std::vector<Sound> sounds; // sorted by start
    std::size_t nextSound = 0;
    double position = 0.0;     // seconds of the piece; before the first bar during the count-in
    double lastTickMs = 0.0;
    double catchUpTo = -1.0e9; // waiting: the notes struck ahead of time
    int startBar = 0;
    int passageFrom = 0, passageTo = 0; // bars, equal: the whole piece
    bool fromTheTop = false;   // the current go takes the whole passage
    double slowest = 1.0;      // speed during the current go
    int shownMissed = 0;

    std::uint32_t midiCursor = 0;
    std::array<std::uint64_t, 2> held {};
    std::map<int, juce::Colour> struck;   // keys down and how right they were
    std::map<int, double> clicked;        // key of the drawn keyboard -> lit until (ms)
    std::map<juce::String, int> records;  // of this session; those of the library are also on disk

    juce::String feedback;
    juce::Colour feedbackColour;
    juce::Rectangle<int> feedbackArea, speedCaption, tempoArea;

    /** Shows the piece like a combo box; opens the picker. */
    class PieceButton final : public juce::Button
    {
    public:
        PieceButton() : juce::Button ({}) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    PieceButton pieceButton;
    juce::ComboBox handsBox;
    juce::TextButton startButton, listenButton, rewindButton { loc ("Début") };
    std::vector<std::unique_ptr<juce::TextButton>> speedButtons;
    juce::Slider speedSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ToggleButton waitToggle { loc ("M'attendre") }, backingToggle { loc ("Accompagnement") }, clickToggle { loc ("Métronome") },
                       loopToggle { loc ("En boucle") }, namesToggle { loc ("Noms des notes") }, octaveToggle { loc ("Octave exacte") };
    SoundSelector soundBox;
    PracticeTimeline timeline;
    FallingNotesView view;
    PiecePicker picker;
    double lastFrameMs = 0.0;
    juce::VBlankAttachment display { &view, [this] { frame(); } }; // the blocks move with the screen; last: it uses the others

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PracticeWidget)
};

} // namespace mbox
