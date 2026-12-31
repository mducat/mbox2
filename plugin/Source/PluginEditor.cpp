#include "PluginEditor.h"

#include <mbox/theory/Scala.h>

#include "widgets/MidiOutputPanel.h"
#include "widgets/composition/FormPanel.h"

namespace theory = mbox::theory;
using mbox::loc;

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

MusicBox2View::MusicBox2View (MusicBox2Processor& p)
    : processor (p), state (p.getAppState()),
      tabs (state, *this),
      tuningPresets (theory::tunings::presets()),
      builtInTunings (tuningPresets.size())
{
    // Tuning
    for (int i = 0; i < static_cast<int> (tuningPresets.size()); ++i)
        tuningBox.addItem (juce::String (tuningPresets[static_cast<std::size_t> (i)].name()), i + 1);
    tuningBox.setTooltip (loc ("Tempérament"));
    tuningBox.onChange = [this]
    {
        const int i = tuningBox.getSelectedItemIndex();
        if (! juce::isPositiveAndBelow (i, static_cast<int> (tuningPresets.size())))
            return;
        const auto& chosen = tuningPresets[static_cast<std::size_t> (i)];
        // Presets keep the current A4; an imported tuning brings its own reference (.kbm).
        state.setTuning (static_cast<std::size_t> (i) < builtInTunings ? chosen.withConcertA (presetConcertA) : chosen);
    };

    scalaButton.setTooltip (loc ("Importer une gamme Scala (.scl, .kbm) ou exporter le tempérament courant"));
    scalaButton.onClick = [this] { showScalaMenu(); };
    addAndMakeVisible (scalaButton);
    scalaFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);

    midiButton.setTooltip (loc ("Sortie MIDI microtonale : jouer le tempérament sur un synthé externe (pitch bend, MPE, MTS SysEx, MTS-ESP)"));
    midiButton.onClick = [this] { showMidiOutputPanel(); };
    addAndMakeVisible (midiButton);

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
    namingBox.addItem (loc ("Do Ré Mi"), 2);
    namingBox.setTooltip (loc ("Notation des notes : anglaise (C D E) ou solfège (Do Ré Mi)"));
    namingBox.onChange = [this]
    {
        state.setNoteNaming (namingBox.getSelectedId() == 2 ? theory::NoteNaming::Solfege : theory::NoteNaming::English);
    };

    // Undo / redo: every change to the piece, whichever tab made it (AppState keeps the history).
    undoButton.onClick = [this] { state.undo(); };
    redoButton.onClick = [this] { state.redo(); };
    undoButton.onRightClick = [this] { showHistoryMenu (false); };
    redoButton.onRightClick = [this] { showHistoryMenu (true); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    // A drag (a note, a chord, a slider) makes one step, however many changes it sends.
    state.isGestureInProgress = [] { return juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown(); };
    // Clicking anywhere gives the editor the keyboard focus, so that Ctrl+Z reaches it.
    setWantsKeyboardFocus (true);

    // Project
    fileButton.setTooltip (loc ("Nouveau projet, ouvrir, enregistrer (fichiers .mbox2)"));
    fileButton.onClick = [this] { showFileMenu(); };
    addAndMakeVisible (fileButton);
    projectLabel.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    projectLabel.setBorderSize ({ 0, 0, 0, 0 });
    projectLabel.setMinimumHorizontalScale (0.75f);
    projectLabel.setEditable (true);
    projectLabel.setColour (juce::Label::backgroundWhenEditingColourId, mbox::colours::panel);
    projectLabel.onEditorShow = [this]
    {
        if (auto* editor = projectLabel.getCurrentTextEditor())
        {
            editor->setText (juce::String::fromUTF8 (state.getProject().name.c_str()), false); // not the invitation to name it
            editor->selectAll();
        }
    };
    projectLabel.onTextChange = [this]
    {
        state.setProjectName (projectLabel.getText().toStdString());
        refreshProject();
    };
    addAndMakeVisible (projectLabel);
    spaceButton.setTooltip (loc ("Espace de travail : le morceau complet, ou une section écrite à part. Tous les onglets travaillent dessus."));
    spaceButton.onClick = [this] { showSpaceMenu(); };

    chordLabel.setJustificationType (juce::Justification::centredRight);
    chordLabel.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    chordLabel.setColour (juce::Label::textColourId, mbox::colours::text);

    for (auto* c : { &tuningBox, &tonicBox, &scaleBox, &namingBox })
        addAndMakeVisible (c);
    addAndMakeVisible (chordLabel);

    // Widgets, chosen by the navigator; some may be in windows of their own.
    tabs.onChange = [this] { refreshTabs(); };
    tabs.onUnusedKey = [this] (const juce::KeyPress& key) { return handleHistoryKey (key) || handleFileKey (key); };
    navigator.onTabChosen = [this] (int index) { tabs.show (index); };
    navigator.onTabMenu = [this] (int index, juce::Component& button) { showTabMenu (index, button); };
    navigator.canDragOut = [this] (int index) { return tabs.canDetach (index); };
    navigator.onTabDraggedOut = [this] (int index, juce::Point<int> screenPosition) { tabs.detach (index, screenPosition); };
    tabs.show (juce::jmax (0, mbox::findWidget (processor.lastTabId)));
    addAndMakeVisible (navigator);
    addAndMakeVisible (tabs);
    addAndMakeVisible (spaceButton); // over the navigator

    state.addListener (this);
    refreshHeader();
    refreshProject();
    refreshHistoryButtons();

    startTimerHz (30);
}

MusicBox2View::~MusicBox2View()
{
    if (const int tab = tabs.getCurrentTab(); juce::isPositiveAndBelow (tab, static_cast<int> (mbox::allWidgets().size())))
        processor.lastTabId = mbox::allWidgets()[static_cast<std::size_t> (tab)].id;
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
    state.isGestureInProgress = nullptr;
    state.removeListener (this);
}

// ---------------------------------------------------------------------------
// Full screen (standalone app only)

void MusicBox2View::parentHierarchyChanged()
{
    Component::parentHierarchyChanged();
    attachToStandaloneWindow();
}

void MusicBox2View::attachToStandaloneWindow()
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
    refreshProject(); // its title
}

bool MusicBox2View::isFullScreen() const
{
    return hostWindow != nullptr
        && juce::Desktop::getInstance().getKioskModeComponent() == hostWindow.getComponent();
}

void MusicBox2View::setFullScreen (bool shouldBeFullScreen)
{
    if (hostWindow == nullptr || shouldBeFullScreen == isFullScreen())
        return;

    // Kiosk mode: the window covers the whole screen, without title bar or task bar.
    juce::Desktop::getInstance().setKioskModeComponent (shouldBeFullScreen ? hostWindow.getComponent() : nullptr, false);
}

bool MusicBox2View::FullScreenKeys::keyPressed (const juce::KeyPress& key, juce::Component*)
{
    if (editor.handleHistoryKey (key) || editor.handleFileKey (key))
        return true;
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

// ---------------------------------------------------------------------------
// Undo / redo

MusicBox2View::HistoryButton::HistoryButton (bool isRedo)
    : juce::Button (isRedo ? loc ("Rétablir") : loc ("Annuler")), redo (isRedo)
{
}

void MusicBox2View::HistoryButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool enabled = isEnabled();
    g.setColour (mbox::colours::text.withAlpha (down ? 0.22f : (highlighted && enabled ? 0.12f : 0.05f)));
    g.fillRoundedRectangle (r, 4.0f);

    // A curved arrow: an arc over the top, its head pointing down on the left (undo) or the right (redo).
    const auto c = r.getCentre();
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.26f;
    juce::Path arc;
    arc.addCentredArc (c.x, c.y + rad * 0.35f, rad, rad, 0.0f, -juce::MathConstants<float>::halfPi * 1.15f,
                       juce::MathConstants<float>::halfPi * 1.15f, true);
    const float sign = redo ? 1.0f : -1.0f;
    const float angle = juce::MathConstants<float>::halfPi * 1.15f;
    const juce::Point<float> tip (c.x + sign * rad * std::sin (angle), c.y + rad * 0.35f - rad * std::cos (angle));
    juce::Path head;
    const float h = rad * 0.75f;
    head.addTriangle (tip.x - h * 0.75f, tip.y - h * 0.35f, tip.x + h * 0.75f, tip.y - h * 0.35f, tip.x, tip.y + h * 0.8f);

    g.setColour (mbox::colours::text.withAlpha (enabled ? 0.95f : 0.3f));
    g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.6f, rad * 0.22f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillPath (head);
}

void MusicBox2View::HistoryButton::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onRightClick)
            onRightClick();
        return;
    }
    juce::Button::mouseDown (e);
}

bool MusicBox2View::keyPressed (const juce::KeyPress& key)
{
    return handleHistoryKey (key);
}

bool MusicBox2View::handleHistoryKey (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (! mods.isCommandDown() || mods.isAltDown())
        return false;
    const int code = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (key.getKeyCode()));
    if (code == 'Z' && ! mods.isShiftDown())
    {
        state.undo();
        return true;
    }
    if ((code == 'Z' && mods.isShiftDown()) || (code == 'Y' && ! mods.isShiftDown()))
    {
        state.redo();
        return true;
    }
    return false;
}

void MusicBox2View::showHistoryMenu (bool redo)
{
    const auto steps = redo ? state.getRedoDescriptions() : state.getUndoDescriptions();
    if (steps.empty())
        return;

    juce::PopupMenu menu;
    menu.addSectionHeader (redo ? loc ("Rétablir jusqu'à...") : loc ("Annuler jusqu'à..."));
    constexpr int kShown = 25;
    for (int i = 0; i < juce::jmin (kShown, static_cast<int> (steps.size())); ++i)
        menu.addItem (i + 1, juce::String (i + 1) + ". " + juce::String::fromUTF8 (steps[static_cast<std::size_t> (i)].c_str()));
    if (static_cast<int> (steps.size()) > kShown)
        menu.addItem (-1, loc ("... ({0} de plus)", juce::String (static_cast<int> (steps.size()) - kShown)), false);

    auto& button = redo ? redoButton : undoButton;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button),
                        [safe = juce::Component::SafePointer<MusicBox2View> (this), redo] (int chosen)
                        {
                            if (safe == nullptr || chosen <= 0)
                                return;
                            if (redo)
                                safe->state.redo (chosen);
                            else
                                safe->state.undo (chosen);
                        });
}

void MusicBox2View::refreshHistoryButtons()
{
    const auto shortcut = [] (const juce::String& keys)
    {
       #if JUCE_MAC
        return juce::String (keys).replace ("Ctrl", "Cmd");
       #else
        return juce::String (keys);
       #endif
    };
    const auto tip = [] (const juce::String& verb, const std::string& what, const juce::String& keys)
    {
        return what.empty() ? verb + " (" + keys + ")"
                            : loc ("{0} : {1} ({2})\nClic droit : historique", verb, what, keys);
    };
    undoButton.setEnabled (state.canUndo());
    redoButton.setEnabled (state.canRedo());
    undoButton.setTooltip (tip (loc ("Annuler"), state.getUndoDescription(), shortcut ("Ctrl+Z")));
    redoButton.setTooltip (tip (loc ("Rétablir"), state.getRedoDescription(), shortcut ("Ctrl+Y")));
}

void MusicBox2View::timerCallback()
{
    processor.applyPendingState();
    if (isShowing())
    {
        tabs.restoreWindows();
        if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
            tabs.followHost();
    }
    // Twice a second at most: comparing with the file writes the whole project.
    if (checkModified && --ticksToCheck <= 0 && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        refreshModified();

    const auto held = processor.getHeldNotes();
    if (held != lastHeld)
    {
        lastHeld = held;
        state.setHeldMidiNotes (decode (held));
    }
}

// ---------------------------------------------------------------------------
// Tabs

void MusicBox2View::showWidget (const juce::String& id)
{
    const int index = mbox::findWidget (id);
    tabs.show (index);
    if (hostWindow != nullptr && ! tabs.isDetached (index))
        hostWindow->toFront (true); // asked from a detached tab
}

void MusicBox2View::refreshTabs()
{
    std::vector<int> detached;
    for (int i = 0; i < static_cast<int> (mbox::allWidgets().size()); ++i)
        if (tabs.isDetached (i))
            detached.push_back (i);
    navigator.setDetachedTabs (detached);
    navigator.setCurrentTab (tabs.getCurrentTab());
}

void MusicBox2View::showTabMenu (int index, juce::Component& button)
{
    juce::PopupMenu menu;
    if (tabs.isDetached (index))
    {
        menu.addItem (1, loc ("Montrer sa fenêtre"));
        menu.addItem (2, loc ("Remettre dans la fenêtre principale"));
        menu.addItem (3, loc ("Remettre tous les onglets"));
    }
    else
    {
        menu.addItem (4, loc ("Ouvrir dans sa propre fenêtre"), tabs.canDetach (index));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&button),
                        [safe = juce::Component::SafePointer<MusicBox2View> (this), index] (int chosen)
                        {
                            if (safe == nullptr || chosen <= 0)
                                return;
                            if (chosen == 2)
                                safe->tabs.attach (index);
                            else if (chosen == 3)
                                safe->tabs.attachAll();
                            if (chosen == 4)
                                safe->tabs.detach (index);
                            else
                                safe->tabs.show (index);
                        });
}

void MusicBox2View::appStateChanged (mbox::AppState&, int changes)
{
    if ((changes & mbox::AppState::notationChanged) != 0)
    {
        populateTonics();
        tabs.repaintAll(); // widgets that only rebuild labels on specific changes still get fresh names
    }
    if ((changes & mbox::AppState::historyChanged) != 0)
        refreshHistoryButtons();
    checkModified = true;
    if ((changes & mbox::AppState::projectChanged) != 0)
        refreshProject();
    refreshHeader();
}

// ---------------------------------------------------------------------------
// Project: its name and the space being worked on

void MusicBox2View::refreshProject()
{
    const auto name = juce::String::fromUTF8 (state.getProject().name.c_str());
    if (! projectLabel.isBeingEdited())
        projectLabel.setText (name.isNotEmpty() ? name : loc ("Nommer le projet…"), juce::dontSendNotification);
    projectLabel.setColour (juce::Label::textColourId, name.isNotEmpty() ? mbox::colours::text : mbox::colours::textDim);
    projectLabel.setTooltip (name.isNotEmpty() ? loc ("{0}\nCliquer pour renommer le projet", name)
                                               : loc ("Cliquer pour nommer le projet"));
    spaceButton.repaint();
    if (hostWindow != nullptr)
        hostWindow->setName (name.isNotEmpty() ? loc ("{0} - Music Box 2", name) : juce::String ("Music Box 2"));
}

// ---------------------------------------------------------------------------
// Project files

void MusicBox2View::refreshModified()
{
    checkModified = false;
    ticksToCheck = 15;
    if (const bool modified = processor.getProjectFiles().isModified(); modified != projectModified)
    {
        projectModified = modified;
        repaint (0, 0, 160, kHeaderHeight);
    }
}

void MusicBox2View::showFileMenu()
{
    const bool standalone = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    const auto item = [&] (int id, const juce::String& text, const juce::String& keys)
    {
        juce::PopupMenu::Item i (text);
        i.itemID = id;
        if (standalone) // in a DAW these keys are the DAW's
            i.shortcutKeyDescription = keys;
        return i;
    };
    auto& files = processor.getProjectFiles();
    juce::PopupMenu menu;
    menu.addItem (item (1, loc ("Nouveau projet"), loc ("Ctrl") + "+N"));
    menu.addItem (item (2, loc ("Ouvrir…"), loc ("Ctrl") + "+O"));
    const auto recent = files.getRecentFiles();
    constexpr int kRecent = 100;
    juce::PopupMenu recentMenu;
    for (int i = 0; i < recent.size(); ++i)
        recentMenu.addItem (kRecent + i, recent[i].getFileNameWithoutExtension() + "   (" + recent[i].getParentDirectory().getFileName() + ")",
                            true, recent[i] == files.getFile());
    menu.addSubMenu (loc ("Projets récents"), recentMenu, ! recent.isEmpty());
    menu.addSeparator();
    menu.addItem (item (3, loc ("Enregistrer"), loc ("Ctrl") + "+S"));
    menu.addItem (item (4, loc ("Enregistrer sous…"), loc ("Ctrl+Maj+S")));
    menu.addSeparator();
    // Also in English, for whoever does not read the current language.
    menu.addSubMenu (mbox::i18n::language() == mbox::i18n::Language::english ? juce::String ("Language") : loc ("Langue") + " / Language",
                     languageMenu());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fileButton),
                        [safe = juce::Component::SafePointer<MusicBox2View> (this), recent] (int chosen)
                        {
                            if (safe == nullptr)
                                return;
                            if (chosen == 1)
                                safe->newProject();
                            else if (chosen == 2)
                                safe->chooseProjectToOpen();
                            else if (chosen == 3 || chosen == 4)
                                safe->saveProject (chosen == 4);
                            else if (chosen >= kRecent)
                                safe->withoutLosingChanges ([safe, file = recent[chosen - kRecent]] { safe->openProject (file); });
                        });
}

juce::PopupMenu MusicBox2View::languageMenu()
{
    // Nothing else to do here: the editor sees the change and builds the view again.
    const auto chosen = mbox::i18n::chosenLanguage();
    juce::PopupMenu menu;
    menu.addItem (loc ("Langue du système"), true, ! chosen, [] { mbox::i18n::chooseLanguage (std::nullopt); });
    menu.addSeparator();
    for (const auto l : mbox::i18n::kLanguages)
        menu.addItem (juce::String::fromUTF8 (mbox::i18n::nativeName (l)), true, chosen == l, [l] { mbox::i18n::chooseLanguage (l); });
    return menu;
}

bool MusicBox2View::handleFileKey (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone || ! mods.isCommandDown() || mods.isAltDown()
        || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0)
        return false;
    const int code = juce::CharacterFunctions::toUpperCase (static_cast<juce::juce_wchar> (key.getKeyCode()));
    if (code == 'S')
        saveProject (mods.isShiftDown());
    else if (code == 'O' && ! mods.isShiftDown())
        chooseProjectToOpen();
    else if (code == 'N' && ! mods.isShiftDown())
        newProject();
    else
        return false;
    return true;
}

void MusicBox2View::newProject()
{
    withoutLosingChanges ([this]
    {
        processor.getProjectFiles().startNew();
        refreshProject();
        refreshModified();
    });
}

void MusicBox2View::chooseProjectToOpen()
{
    withoutLosingChanges ([this]
    {
        projectChooser = std::make_unique<juce::FileChooser> (loc ("Ouvrir un projet"), processor.getProjectFiles().getFolder(),
                                                              juce::String ("*") + mbox::ProjectFiles::kExtension);
        projectChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                     [this] (const juce::FileChooser& fc)
                                     {
                                         if (fc.getResult() != juce::File())
                                             openProject (fc.getResult());
                                     });
    });
}

void MusicBox2View::openProject (const juce::File& file)
{
    if (const auto result = processor.getProjectFiles().open (file); result.failed())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, loc ("Ouvrir un projet"), result.getErrorMessage());
    refreshProject();
    refreshModified();
}

void MusicBox2View::saveProject (bool elsewhere, std::function<void()> next)
{
    auto& files = processor.getProjectFiles();
    if (! elsewhere && files.getFile() != juce::File())
        return writeProject (files.getFile(), next);

    auto name = juce::File::createLegalFileName (juce::String::fromUTF8 (state.getProject().name.c_str())).trim();
    if (name.isEmpty())
        name = files.getFile() != juce::File() ? files.getFile().getFileNameWithoutExtension() : loc ("Mon projet");
    projectChooser = std::make_unique<juce::FileChooser> (loc ("Enregistrer le projet"), files.getFolder().getChildFile (name + mbox::ProjectFiles::kExtension),
                                                          juce::String ("*") + mbox::ProjectFiles::kExtension);
    projectChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                     | juce::FileBrowserComponent::warnAboutOverwriting,
                                 [this, next] (const juce::FileChooser& fc)
                                 {
                                     const auto chosen = fc.getResult(), file = mbox::ProjectFiles::withExtension (chosen);
                                     if (chosen == juce::File())
                                         return;
                                     if (file == chosen || ! file.exists())
                                         return writeProject (file, next);
                                     // The dialog only warned about the name without its extension.
                                     juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                                       .withTitle (loc ("Enregistrer le projet"))
                                                                       .withMessage (loc ("{0} existe déjà. Le remplacer ?", file.getFileName()))
                                                                       .withButton (loc ("Remplacer")).withButton (loc ("Annuler")).withAssociatedComponent (this),
                                                                   [safe = juce::Component::SafePointer<MusicBox2View> (this), file, next] (int answer)
                                                                   {
                                                                       if (safe != nullptr && answer == 1)
                                                                           safe->writeProject (file, next);
                                                                   });
                                 });
}

void MusicBox2View::writeProject (const juce::File& file, const std::function<void()>& next)
{
    if (state.getProject().name.empty()) // an unnamed project takes the name of its file
        state.setProjectName (file.getFileNameWithoutExtension().toStdString());
    const auto result = processor.getProjectFiles().save (file);
    refreshModified();
    if (result.failed())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, loc ("Enregistrer le projet"), result.getErrorMessage());
    else if (next) // later: it may open another file dialog, and this can be the callback of the current one
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<MusicBox2View> (this), next]
        {
            if (safe != nullptr)
                next();
        });
}

void MusicBox2View::withoutLosingChanges (std::function<void()> next)
{
    if (! processor.getProjectFiles().isModified())
        return next();
    const auto name = juce::String::fromUTF8 (state.getProject().name.c_str());
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle (loc ("Modifications non enregistrées"))
                                      .withMessage (loc ("Enregistrer les modifications de {0} ? Sinon, elles seront perdues.", name.isNotEmpty() ? juce::String::fromUTF8 ("\xc2\xab\xc2\xa0") + name + juce::String::fromUTF8 ("\xc2\xa0\xc2\xbb")
                                                                         : loc ("ce projet")))
                                      .withButton (loc ("Enregistrer")).withButton (loc ("Ne pas enregistrer")).withButton (loc ("Annuler"))
                                      .withAssociatedComponent (this),
                                  [safe = juce::Component::SafePointer<MusicBox2View> (this), next] (int answer)
                                  {
                                      if (safe == nullptr)
                                          return;
                                      if (answer == 1)
                                          safe->saveProject (false, next);
                                      else if (answer == 2)
                                          next();
                                  });
}

void MusicBox2View::SpaceButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool piece = state.isInPiece();
    const auto name = theory::displaySectionLabel (state.getSpaceName (state.getCurrentSpace()));
    const auto colour = piece ? mbox::colours::textDim : mbox::composition::sectionColour (name);
    g.setColour (colour.withAlpha (down ? 0.4f : (highlighted ? 0.3f : 0.18f)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (colour.withAlpha (0.8f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    auto content = getLocalBounds().reduced (8, 0);
    const auto arrow = content.removeFromRight (10).toFloat().withSizeKeepingCentre (8.0f, 5.0f);
    juce::Path triangle;
    triangle.addTriangle (arrow.getTopLeft(), arrow.getTopRight(), { arrow.getCentreX(), arrow.getBottom() });
    g.setColour (mbox::colours::text);
    g.fillPath (triangle);
    content.removeFromRight (4);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawFittedText ((piece ? juce::String() : loc ("Section : ")) + juce::String::fromUTF8 (name.c_str()), content,
                      juce::Justification::centredLeft, 1, 0.75f);
}

void MusicBox2View::showSpaceMenu()
{
    const auto& project = state.getProject();
    juce::PopupMenu menu;
    constexpr int kSections = 100; // + index
    menu.addItem (1, juce::String::fromUTF8 (state.getSpaceName (mbox::Project::kPiece).c_str()), true, state.isInPiece());
    if (! project.sections.empty())
        menu.addSectionHeader (loc ("Sections"));
    std::vector<int> ids;
    for (const auto& s : project.sections)
    {
        menu.addItem (kSections + static_cast<int> (ids.size()), juce::String::fromUTF8 (s.name.c_str()), true, s.id == project.currentSpace);
        ids.push_back (s.id);
    }
    menu.addSeparator();
    menu.addItem (2, loc ("Nouvelle section"));
    menu.addItem (3, loc ("Organiser les sections (onglet Projet)"));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&spaceButton),
                        [safe = juce::Component::SafePointer<MusicBox2View> (this), ids] (int chosen)
                        {
                            if (safe == nullptr || chosen <= 0)
                                return;
                            auto& s = safe->state;
                            if (chosen == 1)
                                s.openSpace (mbox::Project::kPiece);
                            else if (chosen == 2)
                                s.openSpace (s.addSection (mbox::trf ("Section {0}", std::to_string (s.getProject().sections.size() + 1))));
                            else if (chosen == 3)
                                safe->showWidget ("project");
                            else
                                s.openSpace (ids[static_cast<std::size_t> (chosen - kSections)]);
                        });
}

void MusicBox2View::populateTonics()
{
    tonicBox.clear (juce::dontSendNotification);
    const int n = state.getDivisions();
    for (int i = 0; i < n; ++i)
        tonicBox.addItem (juce::String (theory::PitchClass (i, n).name()), i + 1);
}

void MusicBox2View::populateScales()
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
                scaleBox.addSectionHeading (loc (f->label));
        }
        scaleBox.addItem (juce::String::fromUTF8 (type->displayName().c_str()), i + 1);
    }
}

void MusicBox2View::refreshHeader()
{
    const auto& tuning = state.getTuning();

    if (tonicBox.getNumItems() != tuning.divisions())
        populateTonics();

    namingBox.setSelectedId (state.getNoteNaming() == theory::NoteNaming::Solfege ? 2 : 1, juce::dontSendNotification);

    // A tuning restored with the project or imported from Scala joins the list.
    const int tuningIndex = addTuning (tuning);
    tuningBox.setSelectedItemIndex (tuningIndex, juce::dontSendNotification);
    if (static_cast<std::size_t> (tuningIndex) < builtInTunings)
        presetConcertA = tuning.concertA();

    const auto& key = state.getKey();
    tonicBox.setSelectedItemIndex (key.tonic().value(), juce::dontSendNotification);
    if (scaleDivisions != tuning.divisions())
        populateScales();
    const auto scaleTypes = theory::scales::all();
    const auto listed = std::find (scaleTypes.begin(), scaleTypes.end(), &key.type());
    if (listed != scaleTypes.end())
        scaleBox.setSelectedId (static_cast<int> (listed - scaleTypes.begin()) + 1, juce::dontSendNotification);
    else // a mode generated by the scale explorer ("Kleismique [7], mode 3")
        scaleBox.setText (juce::String::fromUTF8 (key.type().displayName().c_str()), juce::dontSendNotification);

    const auto chords = state.getRecognisedChords();
    juce::String text;
    if (! state.getActiveNotes().empty())
        text = chords.empty() ? juce::String::fromUTF8 (state.describeActiveChord().c_str()) : juce::String (chords.front().symbol());
    chordLabel.setText (text, juce::dontSendNotification);
}

// ---------------------------------------------------------------------------
// Scala files

int MusicBox2View::findTuning (const theory::Tuning& tuning) const
{
    // Same steps and period: the name and A4 do not matter.
    for (std::size_t i = 0; i < tuningPresets.size(); ++i)
    {
        const auto& t = tuningPresets[i];
        if (t.divisions() != tuning.divisions() || t.isEqual() != tuning.isEqual()
            || std::abs (t.periodCents() - tuning.periodCents()) > 1e-6)
            continue;
        bool same = true;
        for (int s = 1; same && s < t.divisions(); ++s)
            same = std::abs (t.stepCents (s) - tuning.stepCents (s)) < 1e-6;
        if (same)
            return static_cast<int> (i);
    }
    return -1;
}

int MusicBox2View::addTuning (const theory::Tuning& tuning)
{
    if (const int i = findTuning (tuning); i >= 0)
    {
        // An imported tuning picked up a new reference (.kbm alone): remember it.
        if (static_cast<std::size_t> (i) >= builtInTunings)
            tuningPresets[static_cast<std::size_t> (i)] = tuning;
        return i;
    }

    if (tuningPresets.size() == builtInTunings)
        tuningBox.addSectionHeading (loc ("Importés (Scala)"));
    tuningPresets.push_back (tuning);
    const int index = static_cast<int> (tuningPresets.size()) - 1;
    tuningBox.addItem (juce::String::fromUTF8 (tuning.name().c_str()), index + 1);
    return index;
}

void MusicBox2View::showScalaMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, loc ("Importer une gamme (.scl, .kbm)…"));
    menu.addItem (2, loc ("Exporter le tempérament courant (.scl + .kbm)…"));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (scalaButton),
                        [safe = juce::Component::SafePointer<MusicBox2View> (this)] (int result)
                        {
                            if (safe == nullptr)
                                return;
                            if (result == 1)
                                safe->chooseScalaFiles();
                            else if (result == 2)
                                safe->exportScala();
                        });
}

void MusicBox2View::chooseScalaFiles()
{
    scalaChooser = std::make_unique<juce::FileChooser> (
        loc ("Gamme Scala (.scl), avec son mapping clavier (.kbm) si besoin"), scalaFolder, "*.scl;*.kbm");
    scalaChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::canSelectMultipleItems,
                               [this] (const juce::FileChooser& fc) { importScala (fc.getResults()); });
}

void MusicBox2View::importScala (const juce::Array<juce::File>& files)
{
    juce::File sclFile, kbmFile;
    for (const auto& f : files)
    {
        if (f.hasFileExtension ("scl"))
            sclFile = f;
        else if (f.hasFileExtension ("kbm"))
            kbmFile = f;
    }
    if (! sclFile.existsAsFile() && ! kbmFile.existsAsFile())
        return;
    scalaFolder = (sclFile.existsAsFile() ? sclFile : kbmFile).getParentDirectory();

    auto report = [] (juce::MessageBoxIconType icon, const juce::String& title, const juce::String& text)
    {
        juce::AlertWindow::showMessageBoxAsync (icon, title, text);
    };
    auto utf8 = [] (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); };

    // The scale's .kbm, when it sits next to it under the same name.
    bool foundKbm = false;
    if (sclFile.existsAsFile() && ! kbmFile.existsAsFile())
    {
        const auto sibling = sclFile.withFileExtension ("kbm");
        foundKbm = sibling.existsAsFile();
        if (foundKbm)
            kbmFile = sibling;
    }

    std::optional<theory::scala::KeyboardMapping> kbm;
    if (kbmFile.existsAsFile())
    {
        std::string error;
        kbm = theory::scala::parseKbm (kbmFile.loadFileAsString().toStdString(), &error);
        if (! kbm)
            return report (juce::MessageBoxIconType::WarningIcon, kbmFile.getFileName(), utf8 (error));
    }

    // A .kbm alone: the current tuning keeps its steps and takes the mapping's reference frequency.
    const auto& current = state.getTuning();
    theory::scala::ScaleFile scl;
    std::string name = current.name();
    if (sclFile.existsAsFile())
    {
        std::string error;
        auto parsed = theory::scala::parseScl (sclFile.loadFileAsString().toStdString(), &error);
        if (! parsed)
            return report (juce::MessageBoxIconType::WarningIcon, sclFile.getFileName(), utf8 (error));
        scl = std::move (*parsed);
        name = sclFile.getFileNameWithoutExtension().toStdString();
    }
    else
    {
        for (int s = 1; s < current.divisions(); ++s)
            scl.cents.push_back (current.stepCents (s));
        scl.cents.push_back (current.periodCents());
    }

    auto imported = theory::scala::toTuning (scl, kbm ? &*kbm : nullptr, name);
    if (! sclFile.existsAsFile())
        imported.tuning = current.withConcertA (imported.tuning.concertA());

    state.setTuning (imported.tuning);
    refreshHeader();

    juce::StringArray notes;
    if (foundKbm)
        notes.add (loc ("Mapping clavier trouvé à côté : {0}", kbmFile.getFileName()));
    for (const auto& w : imported.warnings)
        notes.add (utf8 (w));
    if (! imported.warnings.empty())
    {
        auto text = utf8 (scl.description).trim();
        if (text.isNotEmpty())
            text << "\n\n";
        report (juce::MessageBoxIconType::InfoIcon, loc ("Gamme importée : {0}", juce::String (name)),
                text + notes.joinIntoString ("\n"));
    }
}

void MusicBox2View::exportScala()
{
    const auto tuning = state.getTuning();
    const auto suggested = scalaFolder.getChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (tuning.name().c_str())))
                               .withFileExtension ("scl");
    scalaChooser = std::make_unique<juce::FileChooser> (loc ("Exporter le tempérament (un .kbm est écrit à côté)"),
                                                        suggested, "*.scl");
    scalaChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                   | juce::FileBrowserComponent::warnAboutOverwriting,
                               [this, tuning] (const juce::FileChooser& fc)
                               {
                                   const auto chosen = fc.getResult();
                                   if (chosen == juce::File())
                                       return;
                                   const auto sclFile = chosen.withFileExtension ("scl");
                                   const auto kbmFile = chosen.withFileExtension ("kbm");
                                   scalaFolder = sclFile.getParentDirectory();
                                   const bool ok = sclFile.replaceWithText (juce::String::fromUTF8 (theory::scala::writeScl (tuning).c_str()))
                                                && kbmFile.replaceWithText (juce::String::fromUTF8 (theory::scala::writeKbm (tuning).c_str()));
                                   if (! ok)
                                       juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Scala",
                                                                               loc ("Écriture impossible : {0}", sclFile.getFullPathName()));
                               });
}

void MusicBox2View::showMidiOutputPanel()
{
    auto panel = std::make_unique<mbox::MidiOutputPanel> (processor.getManualNoteOutput(), state);
    juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (&midiButton, midiButton.getLocalBounds()), this);
}

void MusicBox2View::paint (juce::Graphics& g)
{
    g.fillAll (mbox::colours::background);

    if (projectModified && processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        const auto r = fileButton.getBounds().withX (fileButton.getRight() + 6).withWidth (50);
        g.setColour (mbox::colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (loc ("modifié"), r, juce::Justification::centredLeft);
    }
}

void MusicBox2View::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (kHeaderHeight).reduced (16, 12);

    auto projectArea = header.removeFromLeft (122);
    fileButton.setBounds (projectArea.getX(), 7, 64, 22);
    projectLabel.setBounds (projectArea.withY (31).withHeight (20));
    header.removeFromLeft (6);
    undoButton.setBounds (header.removeFromLeft (30));
    header.removeFromLeft (2);
    redoButton.setBounds (header.removeFromLeft (30));
    header.removeFromLeft (14);
    tuningBox.setBounds (header.removeFromLeft (100));
    header.removeFromLeft (4);
    scalaButton.setBounds (header.removeFromLeft (48));
    header.removeFromLeft (4);
    midiButton.setBounds (header.removeFromLeft (44));
    header.removeFromLeft (12);
    tonicBox.setBounds (header.removeFromLeft (90));
    header.removeFromLeft (6);
    // The scale list gives up some width in a narrow window, so that the naming stays visible.
    scaleBox.setBounds (header.removeFromLeft (juce::jlimit (130, 180, header.getWidth() - 12 - 110)));
    header.removeFromLeft (12);
    namingBox.setBounds (header.removeFromLeft (110));
    chordLabel.setBounds (header);

    navigator.setBounds (area.removeFromTop (mbox::TabNavigator::kHeight));
    const int spaceWidth = juce::jlimit (130, 220, getWidth() / 5);
    navigator.setTabRowInset (spaceWidth + 16);
    spaceButton.setBounds (navigator.getBounds().removeFromBottom (mbox::TabNavigator::kTabRowHeight)
                               .removeFromRight (spaceWidth + 8).withTrimmedRight (8).withTrimmedTop (4).withTrimmedBottom (2));
    tabs.setBounds (area);
}

// ---------------------------------------------------------------------------
// The window

MusicBox2Editor::MusicBox2Editor (MusicBox2Processor& p) : AudioProcessorEditor (&p), processor (p)
{
    mbox::i18n::applyPreferredLanguage();
    processor.getAppState().respellSolfege();
    buildView();
    setResizable (true, true);
    // No real upper bound, so that the standalone window can be maximised or go full screen.
    setResizeLimits (760, 480, 16384, 16384);
    setSize (processor.lastEditorWidth, processor.lastEditorHeight);
    startTimerHz (5);
}

MusicBox2Editor::~MusicBox2Editor() = default;

void MusicBox2Editor::buildView()
{
    language = mbox::i18n::language();
    view.reset(); // first: it remembers its tab in the processor
    view = std::make_unique<MusicBox2View> (processor);
    addAndMakeVisible (*view);
    resized();
}

void MusicBox2Editor::resized()
{
    if (view != nullptr)
        view->setBounds (getLocalBounds());
}

void MusicBox2Editor::timerCallback()
{
    // Not in the middle of a drag, nor under an open dialog.
    if (language != mbox::i18n::language() && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()
        && juce::ModalComponentManager::getInstance()->getNumModalComponents() == 0)
    {
        processor.getAppState().respellSolfege();
        buildView();
    }
}
