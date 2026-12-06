#pragma once

#include "PluginProcessor.h"
#include "widgets/WidgetRegistry.h"

#include <juce_gui_basics/juce_gui_basics.h>

/**
    Main window: a header with the shared settings (tuning, key) and the
    recognised chord, then one tab per widget of mbox::allWidgets().
*/
class MusicBox2Editor final : public juce::AudioProcessorEditor,
                              private mbox::AppState::Listener,
                              private juce::Timer
{
public:
    explicit MusicBox2Editor (MusicBox2Processor&);
    ~MusicBox2Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

private:
    /** In the standalone app: F11 toggles full screen, Escape leaves it. */
    struct FullScreenKeys final : public juce::KeyListener
    {
        explicit FullScreenKeys (MusicBox2Editor& e) : editor (e) {}
        bool keyPressed (const juce::KeyPress&, juce::Component*) override;
        MusicBox2Editor& editor;
    };

    void attachToStandaloneWindow();
    void setFullScreen (bool shouldBeFullScreen);
    bool isFullScreen() const;

    void timerCallback() override;
    void appStateChanged (mbox::AppState&, int changes) override;

    void refreshHeader();
    void populateTonics();
    void populateScales();

    MusicBox2Processor& processor;
    mbox::AppState& state;
    std::array<std::uint64_t, 2> lastHeld {};

    juce::ComboBox tuningBox, tonicBox, scaleBox, namingBox;
    int scaleDivisions = 0; // tuning the scale list was built for
    juce::Label chordLabel;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    std::vector<mbox::theory::Tuning> tuningPresets;

    FullScreenKeys fullScreenKeys { *this };
    juce::Component::SafePointer<juce::DocumentWindow> hostWindow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicBox2Editor)
};
