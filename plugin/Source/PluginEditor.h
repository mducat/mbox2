#pragma once

#include "PluginProcessor.h"
#include "state/Localisation.h"
#include "widgets/DetachableTabs.h"
#include "widgets/TabNavigator.h"
#include "widgets/WidgetRegistry.h"

#include <juce_gui_basics/juce_gui_basics.h>

/**
    What the main window shows: a header with the shared settings (tuning, key) and the
    recognised chord, then the widgets of mbox::allWidgets(), reached through a
    two-level navigation (mbox::TabNavigator: groups, then their tabs). A tab can be
    detached into a window of its own (mbox::DetachableTabs).
*/
class MusicBox2View final : public juce::Component,
                            public mbox::EditorServices,
                            private mbox::AppState::Listener,
                            private juce::Timer
{
public:
    explicit MusicBox2View (MusicBox2Processor&);
    ~MusicBox2View() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

    MusicBox2Processor& getMusicBoxProcessor() override { return processor; }
    void showWidget (const juce::String& id) override;

private:
    /** In the standalone app: F11 toggles full screen, Escape leaves it. */
    struct FullScreenKeys final : public juce::KeyListener
    {
        explicit FullScreenKeys (MusicBox2View& e) : editor (e) {}
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        MusicBox2View& editor;
    };

    /** Undo / redo arrow of the header; a right click lists the steps. */
    struct HistoryButton final : public juce::Button
    {
        explicit HistoryButton (bool isRedo);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        void mouseDown (const juce::MouseEvent&) override;
        std::function<void()> onRightClick;
        const bool redo;
    };

    /** Ctrl+Z / Ctrl+Y / Ctrl+Shift+Z (Cmd on macOS); true if the key was one of them. */
    bool handleHistoryKey (const juce::KeyPress&);
    void showHistoryMenu (bool redo);
    void refreshHistoryButtons();

    void attachToStandaloneWindow();
    void setFullScreen (bool shouldBeFullScreen);
    bool isFullScreen() const;
    static juce::PopupMenu languageMenu();

    void timerCallback() override;
    void appStateChanged (mbox::AppState&, int changes) override;

    void refreshHeader();

    // Scala files (.scl / .kbm): import into the tuning list, export the current tuning.
    void showScalaMenu();
    void chooseScalaFiles();
    void importScala (const juce::Array<juce::File>& files);
    void exportScala();
    int findTuning (const mbox::theory::Tuning&) const; // index in tuningPresets, -1 if absent
    int addTuning (const mbox::theory::Tuning&);         // adds it to the list if absent
    void showMidiOutputPanel(); // microtonal MIDI output settings, in a call-out
    void populateTonics();
    void populateScales();

    MusicBox2Processor& processor;
    mbox::AppState& state;
    std::array<std::uint64_t, 2> lastHeld {};

    juce::ComboBox tuningBox, tonicBox, scaleBox, namingBox;
    int scaleDivisions = 0; // tuning the scale list was built for
    juce::Label chordLabel;
    mbox::DetachableTabs tabs; // every widget, chosen by the navigator
    void refreshTabs();
    void showTabMenu (int widgetIndex, juce::Component& button);
    mbox::TabNavigator navigator;
    std::vector<mbox::theory::Tuning> tuningPresets; // the N-TET presets, then the imported tunings
    std::size_t builtInTunings = 0;
    double presetConcertA = 440.0; // A4 of the last N-TET preset used (an imported .kbm must not move it)
    juce::TextButton scalaButton { "Scala" };
    HistoryButton undoButton { false }, redoButton { true };
    juce::TextButton midiButton { "MIDI" };
    juce::Label projectLabel; // name of the project, under the title: a click edits it
    /** Shows the space every tab works on (the piece or a section) and opens another one. */
    struct SpaceButton final : public juce::Button
    {
        explicit SpaceButton (mbox::AppState& s) : juce::Button (mbox::loc ("Espace de travail")), state (s) {}
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
        mbox::AppState& state;
    };
    SpaceButton spaceButton { state };
    void showSpaceMenu();
    void refreshProject();

    // Project files (ProjectFiles does the work, the editor asks the questions).
    juce::TextButton fileButton { mbox::loc ("Fichier") };
    std::unique_ptr<juce::FileChooser> projectChooser;
    bool projectModified = false, checkModified = true;
    int ticksToCheck = 0;
    void showFileMenu();
    bool handleFileKey (const juce::KeyPress&); // Ctrl+N / O / S / Shift+S, in the standalone
    void newProject();
    void chooseProjectToOpen();
    void openProject (const juce::File&);
    /** Saves to the project's file, or asks for one; then calls `next` if it was saved. */
    void saveProject (bool elsewhere, std::function<void()> next = {});
    void writeProject (const juce::File&, const std::function<void()>& next);
    /** Calls `next` once the changes not saved are saved or given up. */
    void withoutLosingChanges (std::function<void()> next);
    void refreshModified();
    std::unique_ptr<juce::FileChooser> scalaChooser;
    juce::File scalaFolder;

    juce::TooltipWindow tooltips { this, 600 }; // one for the whole window: every tab only has to set its tooltips

    FullScreenKeys fullScreenKeys { *this };
    juce::Component::SafePointer<juce::DocumentWindow> hostWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicBox2View)
};

/**
    The window itself: its size, and the view inside. Every text is set when the
    view is built, so choosing another language builds a new view.
*/
class MusicBox2Editor final : public juce::AudioProcessorEditor,
                              private juce::Timer
{
public:
    explicit MusicBox2Editor (MusicBox2Processor&);
    ~MusicBox2Editor() override;

    void resized() override;

private:
    void timerCallback() override; // the language may have been changed by another instance
    void buildView();

    MusicBox2Processor& processor;
    mbox::i18n::Language language {};
    std::unique_ptr<MusicBox2View> view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicBox2Editor)
};
