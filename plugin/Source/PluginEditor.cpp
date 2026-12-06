#include "PluginEditor.h"

namespace theory = mbox::theory;

namespace
{
    constexpr int kHeaderHeight = 56;

    std::vector<int> decode (const std::array<std::uint64_t, 2>& mask)
    {
        std::vector<int> notes;
        for (int n = 0; n < 128; ++n)
            if ((mask[static_cast<std::size_t> (n / 64)] >> (n % 64)) & 1u)
                notes.push_back (n);
        return notes;
    }
} // namespace

MusicBox2Editor::MusicBox2Editor (MusicBox2Processor& p)
    : AudioProcessorEditor (&p), processor (p), state (p.getAppState()),
      tuningPresets (theory::tunings::presets())
{
    // Tuning
    for (int i = 0; i < static_cast<int> (tuningPresets.size()); ++i)
        tuningBox.addItem (juce::String (tuningPresets[static_cast<std::size_t> (i)].name()), i + 1);
    tuningBox.setTooltip ("Tempérament");
    tuningBox.onChange = [this]
    {
        const int i = tuningBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow (i, static_cast<int> (tuningPresets.size())))
            state.setTuning (tuningPresets[static_cast<std::size_t> (i)].withConcertA (state.getTuning().concertA()));
    };

    // Key
    // Scale ids = index in scales::all() + 1; the list is rebuilt for each tuning (populateScales).
    auto applyKey = [this]
    {
        const auto scaleTypes = theory::scales::all();
        const int t = tonicBox.getSelectedItemIndex();
        const int s = scaleBox.getSelectedId() - 1;
        if (t >= 0 && juce::isPositiveAndBelow (s, static_cast<int> (scaleTypes.size())))
            state.setKey (theory::PitchClass (t, state.getDivisions()), *scaleTypes[static_cast<std::size_t> (s)]);
    };
    tonicBox.onChange = applyKey;
    scaleBox.onChange = applyKey;

    // Note naming
    namingBox.addItem ("C D E", 1);
    namingBox.addItem (juce::String::fromUTF8 ("Do R\xc3\xa9 Mi"), 2);
    namingBox.setTooltip (juce::String::fromUTF8 ("Notation des notes : anglaise (C D E) ou solf\xc3\xa8ge (Do R\xc3\xa9 Mi)"));
    namingBox.onChange = [this]
    {
        state.setNoteNaming (namingBox.getSelectedId() == 2 ? theory::NoteNaming::Solfege : theory::NoteNaming::English);
    };

    chordLabel.setJustificationType (juce::Justification::centredRight);
    chordLabel.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    chordLabel.setColour (juce::Label::textColourId, mbox::colours::text);

    for (auto* c : { &tuningBox, &tonicBox, &scaleBox, &namingBox })
        addAndMakeVisible (c);
    addAndMakeVisible (chordLabel);

    // Widgets
    tabs.setTabBarDepth (30);
    tabs.setOutline (0);
    for (const auto& info : mbox::allWidgets())
        tabs.addTab (info.title, mbox::colours::background, info.create (state).release(), true);
    tabs.setCurrentTabIndex (juce::jlimit (0, juce::jmax (0, tabs.getNumTabs() - 1), processor.lastTabIndex));
    addAndMakeVisible (tabs);

    state.addListener (this);
    refreshHeader();

    setResizable (true, true);
    // No real upper bound, so that the standalone window can be maximised or go full screen.
    setResizeLimits (760, 480, 16384, 16384);
    setSize (processor.lastEditorWidth, processor.lastEditorHeight);
    startTimerHz (30);
}

MusicBox2Editor::~MusicBox2Editor()
{
    processor.lastTabIndex = tabs.getCurrentTabIndex();
    // Remember the windowed size, not the size of the whole screen.
    const bool fillsScreen = isFullScreen() || (hostWindow != nullptr && hostWindow->isFullScreen());
    if (! fillsScreen)
    {
        processor.lastEditorWidth = getWidth();
        processor.lastEditorHeight = getHeight();
    }
    if (hostWindow != nullptr)
    {
        if (isFullScreen())
            juce::Desktop::getInstance().setKioskModeComponent (nullptr);
        hostWindow->removeKeyListener (&fullScreenKeys);
    }
    state.removeListener (this);
}

// ---------------------------------------------------------------------------
// Full screen (standalone app only)

void MusicBox2Editor::parentHierarchyChanged()
{
    AudioProcessorEditor::parentHierarchyChanged();
    attachToStandaloneWindow();
}

void MusicBox2Editor::attachToStandaloneWindow()
{
    if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        return;

    auto* window = dynamic_cast<juce::DocumentWindow*> (getTopLevelComponent());
    if (window == hostWindow.getComponent())
        return;

    if (hostWindow != nullptr)
        hostWindow->removeKeyListener (&fullScreenKeys);
    hostWindow = window;
    if (window == nullptr)
        return;

    // JUCE's standalone window only has "minimise" and "close": add "maximise"
    // (double-clicking the title bar maximises too).
    window->setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false);
    window->addKeyListener (&fullScreenKeys);
}

bool MusicBox2Editor::isFullScreen() const
{
    return hostWindow != nullptr
        && juce::Desktop::getInstance().getKioskModeComponent() == hostWindow.getComponent();
}

void MusicBox2Editor::setFullScreen (bool shouldBeFullScreen)
{
    if (hostWindow == nullptr || shouldBeFullScreen == isFullScreen())
        return;

    // Kiosk mode: the window covers the whole screen, without title bar or task bar.
    juce::Desktop::getInstance().setKioskModeComponent (shouldBeFullScreen ? hostWindow.getComponent() : nullptr, false);
}

bool MusicBox2Editor::FullScreenKeys::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (key == juce::KeyPress (juce::KeyPress::F11Key))
    {
        editor.setFullScreen (! editor.isFullScreen());
        return true;
    }
    if (key == juce::KeyPress (juce::KeyPress::escapeKey) && editor.isFullScreen())
    {
        editor.setFullScreen (false);
        return true;
    }
    return false;
}

void MusicBox2Editor::timerCallback()
{
    processor.applyPendingState();

    const auto held = processor.getHeldNotes();
    if (held != lastHeld)
    {
        lastHeld = held;
        state.setHeldMidiNotes (decode (held));
    }
}

void MusicBox2Editor::appStateChanged (mbox::AppState&, int changes)
{
    if ((changes & mbox::AppState::notationChanged) != 0)
    {
        populateTonics();
        // Widgets that only rebuild labels on specific changes still get fresh names.
        std::function<void (juce::Component&)> repaintTree = [&repaintTree] (juce::Component& c)
        {
            c.repaint();
            for (auto* child : c.getChildren())
                repaintTree (*child);
        };
        repaintTree (tabs);
    }
    refreshHeader();
}

void MusicBox2Editor::populateTonics()
{
    tonicBox.clear (juce::dontSendNotification);
    const int n = state.getDivisions();
    for (int i = 0; i < n; ++i)
        tonicBox.addItem (juce::String (theory::PitchClass (i, n).name()), i + 1);
}

void MusicBox2Editor::populateScales()
{
    scaleDivisions = state.getDivisions();
    scaleBox.clear (juce::dontSendNotification);

    const auto scaleTypes = theory::scales::all();
    std::string_view family;
    for (int i = 0; i < static_cast<int> (scaleTypes.size()); ++i)
    {
        const auto* type = scaleTypes[static_cast<std::size_t> (i)];
        if (! theory::scales::usableIn (*type, scaleDivisions))
            continue;
        if (type->family != family)
        {
            family = type->family;
            if (const auto* f = theory::scales::familyOf (*type))
                scaleBox.addSectionHeading (juce::String::fromUTF8 (std::string (f->label).c_str()));
        }
        scaleBox.addItem (juce::String::fromUTF8 (std::string (type->displayName()).c_str()), i + 1);
    }
}

void MusicBox2Editor::refreshHeader()
{
    const auto& tuning = state.getTuning();

    if (tonicBox.getNumItems() != tuning.divisions())
        populateTonics();

    namingBox.setSelectedId (state.getNoteNaming() == theory::NoteNaming::Solfege ? 2 : 1, juce::dontSendNotification);

    int tuningIndex = -1;
    for (int i = 0; i < static_cast<int> (tuningPresets.size()); ++i)
        if (tuningPresets[static_cast<std::size_t> (i)].divisions() == tuning.divisions()
            && tuningPresets[static_cast<std::size_t> (i)].isEqual() == tuning.isEqual())
            tuningIndex = i;
    if (tuningIndex >= 0)
        tuningBox.setSelectedItemIndex (tuningIndex, juce::dontSendNotification);
    else
        tuningBox.setText (juce::String (tuning.name()), juce::dontSendNotification);

    const auto& key = state.getKey();
    tonicBox.setSelectedItemIndex (key.tonic().value(), juce::dontSendNotification);
    if (scaleDivisions != tuning.divisions())
        populateScales();
    const auto scaleTypes = theory::scales::all();
    const auto listed = std::find (scaleTypes.begin(), scaleTypes.end(), &key.type());
    if (listed != scaleTypes.end())
        scaleBox.setSelectedId (static_cast<int> (listed - scaleTypes.begin()) + 1, juce::dontSendNotification);
    else // a mode generated by the scale explorer ("Kleismique [7], mode 3")
        scaleBox.setText (juce::String::fromUTF8 (std::string (key.type().displayName()).c_str()), juce::dontSendNotification);

    const auto chords = state.getRecognisedChords();
    juce::String text;
    if (! state.getActiveNotes().empty())
        text = chords.empty() ? juce::String::fromUTF8 (state.describeActiveChord().c_str()) : juce::String (chords.front().symbol());
    chordLabel.setText (text, juce::dontSendNotification);
}

void MusicBox2Editor::paint (juce::Graphics& g)
{
    g.fillAll (mbox::colours::background);

    auto header = getLocalBounds().removeFromTop (kHeaderHeight).reduced (16, 0);
    g.setColour (mbox::colours::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Music Box 2", header, juce::Justification::centredLeft);
}

void MusicBox2Editor::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (kHeaderHeight).reduced (16, 12);

    header.removeFromLeft (160); // title
    tuningBox.setBounds (header.removeFromLeft (100));
    header.removeFromLeft (12);
    tonicBox.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (6);
    scaleBox.setBounds (header.removeFromLeft (220));
    header.removeFromLeft (12);
    namingBox.setBounds (header.removeFromLeft (110));
    chordLabel.setBounds (header);

    tabs.setBounds (area);
}
