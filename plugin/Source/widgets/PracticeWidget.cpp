#include "PracticeWidget.h"

#include "../PluginProcessor.h"
#include "composition/LibraryPanel.h"

#include <mbox/theory/NoteNaming.h>
#include <mbox/theory/PieceLibrary.h>
#include <mbox/theory/SightReading.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace mbox
{

namespace practice = theory::practice;

namespace
{
    const char* const kSpacePrefix = "space:"; // ids of the picker for the spaces of the project; the others are those of the library
    constexpr double kSpeeds[] { 10.0, 25.0, 50.0, 75.0, 100.0 };
    constexpr double kLookAhead = 0.12;       // seconds of sound scheduled in advance
    constexpr double kKeyMargin = 0.04;       // a key takes up to a timer period to get here
    constexpr double kCatchUp = 5.0;

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String dot() { return juce::String::fromUTF8 (" \xc2\xb7 "); }
    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    /** Best scores on the pieces of the library, kept on the computer. */
    juce::PropertiesFile::Options recordsFile()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "Music Box 2 practice";
        options.filenameSuffix = ".settings";
        options.folderName = "Music Box 2";
        options.osxLibrarySubFolder = "Application Support";
        return options;
    }

    bool isDown (const std::array<std::uint64_t, 2>& mask, int key)
    {
        return ((mask[static_cast<std::size_t> (key / 64)] >> (key % 64)) & 1u) != 0;
    }
} // namespace

PracticeWidget::PracticeWidget (AppState& s) : Widget (s)
{
    setWantsKeyboardFocus (true);

    pieceButton.setTooltip (loc ("Le morceau à travailler : celui qui est ouvert dans l'application, ou un morceau de la bibliothèque"));
    pieceButton.onClick = [this] { picker.isVisible() ? closePicker() : openPicker(); };
    picker.onClosed = [this] { closePicker(); };
    picker.onChosen = [this] (const juce::String& id)
    {
        closePicker();
        choosePiece (id);
    };
    addChildComponent (picker);

    startButton.onClick = [this] { mode == Mode::stopped ? start (Mode::playing) : stop(); };
    startButton.setTooltip (loc ("Lance le morceau après un décompte, ou l'arrête (Espace). Il repart de la mesure où il s'est arrêté."));
    listenButton.setButtonText (loc ("Écouter"));
    listenButton.setTooltip (loc ("L'application joue tout, au même ralenti, pour voir et entendre le passage"));
    listenButton.onClick = [this]
    {
        stop();
        start (Mode::listening);
    };
    rewindButton.setTooltip (loc ("Revient au début du morceau, ou du passage choisi (Entrée)"));
    rewindButton.onClick = [this] { rewind(); };

    for (const double percent : kSpeeds)
    {
        auto& b = *speedButtons.emplace_back (std::make_unique<juce::TextButton> (juce::String::fromUTF8 ("\xc3\x97") + decimal (juce::String (percent / 100.0))));
        b.setTooltip (loc ("Vitesse par rapport au tempo du morceau"));
        b.onClick = [this, percent] { setSpeed (percent); };
        addAndMakeVisible (b);
    }
    speedSlider.setRange (10.0, 150.0, 1.0);
    speedSlider.setValue (50.0, juce::dontSendNotification);
    speedSlider.setTextValueSuffix (" %");
    speedSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
    speedSlider.setDoubleClickReturnValue (true, 100.0);
    speedSlider.setTooltip (loc ("Vitesse par rapport au tempo du morceau"));
    speedSlider.onValueChange = [this]
    {
        slowest = juce::jmin (slowest, speed());
        if (run != nullptr)
            run->setTolerance (practice::toleranceSeconds (speed()));
        refreshControls();
        if (mode == Mode::stopped)
            showInvitation();
    };

    handsBox.addItem (loc ("Deux mains"), 1);
    handsBox.addItem (loc ("Main droite"), 2);
    handsBox.addItem (loc ("Main gauche"), 3);
    handsBox.setSelectedId (1, juce::dontSendNotification);
    handsBox.setTooltip (loc ("Les notes à jouer : bleues pour la main droite, orange pour la gauche. L'application répartit elle-même les accords entre les mains."));
    handsBox.onChange = [this]
    {
        stop();
        run.reset();
        refreshLooks();
        showInvitation();
    };

    waitToggle.setTooltip (loc ("Le morceau s'arrête sur chaque note tant que la bonne touche n'est pas jouée, au lieu d'avancer en mesure"));
    waitToggle.onClick = [this]
    {
        stop();
        refreshControls();
        showInvitation();
    };
    backingToggle.setToggleState (true, juce::dontSendNotification);
    backingToggle.setTooltip (loc ("L'application joue l'autre main et les percussions du morceau"));
    clickToggle.setTooltip (loc ("Bat les temps pendant le morceau (le décompte s'entend toujours)"));
    loopToggle.setTooltip (loc ("Recommence sans s'arrêter. Pour travailler quelques mesures, les sélectionner en glissant sur la frise."));
    namesToggle.setToggleState (true, juce::dontSendNotification);
    namesToggle.setTooltip (loc ("Le nom des notes sur les blocs"));
    namesToggle.onClick = [this]
    {
        view.setShowsNames (namesToggle.getToggleState());
        view.repaint();
    };
    octaveToggle.setToggleState (true, juce::dontSendNotification);
    octaveToggle.setTooltip (loc ("Décoché : la bonne note compte dans n'importe quelle octave, pratique avec un petit clavier"));
    octaveToggle.onClick = [this] { stop(); };
    soundBox.setTooltip (loc ("Son du piano de l'application. Muet : si le clavier a déjà son propre son."));

    timeline.setTooltip (loc ("Clic : partir de cette mesure. Glisser : choisir un passage à travailler. Clic hors du passage : tout le morceau."));
    timeline.onBarClicked = [this] (int bar)
    {
        if (! isWholePiece() && (bar < passageFrom || bar >= passageTo))
        {
            passageFrom = passageTo = 0;
            timeline.setPassage (0, 0);
        }
        goToBar (bar);
    };
    timeline.onPassageChosen = [this] (int from, int to)
    {
        passageFrom = from;
        passageTo = to;
        timeline.setPassage (from, to);
        goToBar (from);
    };

    view.nameOf = [this] (int key)
    {
        const auto name = keyNames.find (key % 12);
        return name != keyNames.end() ? name->second : juce::String();
    };
    view.onKeyClicked = [this] (int key)
    {
        grabKeyboardFocus();
        clicked[key] = nowMs() + 250.0;
        keyStruck (key, nowMs());
    };

    for (auto* c : std::initializer_list<juce::Component*> { &pieceButton, &startButton, &listenButton, &rewindButton, &speedSlider, &handsBox, &waitToggle,
                                                             &backingToggle, &clickToggle, &loopToggle, &namesToggle, &octaveToggle, &soundBox, &timeline, &view })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (*c);
    }
    for (auto& b : speedButtons)
        b->setWantsKeyboardFocus (false);

    // Something to play at once, when nothing is written yet.
    if (state.getProgression().empty())
        pieceId = "beethoven-ode-to-joy";
    refreshPieceButton();
    refreshControls();
}

PracticeWidget::~PracticeWidget() { stopTimer(); }

void PracticeWidget::visibilityChanged() { parentHierarchyChanged(); }

void PracticeWidget::parentHierarchyChanged()
{
    if (isShowing())
    {
        if (! isTimerRunning())
        {
            // What was played on another tab is not an answer.
            if (auto* processor = findProcessor (*this))
                midiCursor = processor->getNoteOnLog().end();
            if (pieceIsStale)
                loadPiece();
            startTimerHz (60);
        }
    }
    else if (isTimerRunning())
    {
        stop();
        stopTimer();
    }
}

void PracticeWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::projectChanged | AppState::notationChanged)) != 0)
        refreshPieceButton();
    constexpr int heard = AppState::progressionChanged | AppState::linesChanged | AppState::meterChanged | AppState::accompanimentChanged
                        | AppState::formChanged | AppState::rhythmChanged | AppState::projectChanged | AppState::tempoChanged | AppState::keyChanged;
    constexpr int always = AppState::tuningChanged | AppState::notationChanged | AppState::intonationChanged;
    if ((changes & always) != 0 || ((changes & heard) != 0 && pieceId.isEmpty()))
        pieceIsStale = true; // the timer loads it, once for all the changes of an action
}

//==============================================================================
void PracticeWidget::PieceButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (findColour (juce::ComboBox::backgroundColourId).brighter (down ? 0.2f : highlighted ? 0.1f : 0.0f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    auto label = getLocalBounds().reduced (8, 0);
    const auto arrow = label.removeFromRight (14).toFloat().withSizeKeepingCentre (11.0f, 5.0f);
    juce::Path p;
    p.startNewSubPath (arrow.getTopLeft());
    p.lineTo (arrow.getCentreX(), arrow.getBottom());
    p.lineTo (arrow.getTopRight());
    g.setColour (colours::text);
    g.strokePath (p, juce::PathStrokeType (2.0f));
    g.setFont (juce::FontOptions (15.0f));
    g.drawFittedText (getButtonText(), label.withTrimmedRight (6), juce::Justification::centredLeft, 1, 0.75f);
}

void PracticeWidget::refreshPieceButton()
{
    const auto* chosen = theory::findLibraryPiece (pieceId.toStdString());
    pieceButton.setButtonText (chosen != nullptr ? loc (chosen->title)
                                                 : loc ("Ouvert : {0}", utf8 (theory::displaySectionLabel (state.getSpaceName (state.getCurrentSpace())))));
}

void PracticeWidget::openPicker()
{
    stop();
    std::vector<PiecePicker::Piece> pieces;
    const auto addSpace = [&] (int space)
    {
        PiecePicker::Piece p;
        p.id = kSpacePrefix + juce::String (space);
        p.title = utf8 (theory::displaySectionLabel (state.getSpaceName (space)));
        p.author = space == Project::kPiece ? utf8 (state.getProject().name) : loc ("Section");
        pieces.push_back (std::move (p));
    };
    addSpace (Project::kPiece);
    for (const auto& s : state.getProject().sections)
        addSpace (s.id);

    // The best score of each piece, a slower one being worth less.
    std::map<juce::String, std::pair<int, int>> best; // score, speed
    juce::PropertiesFile file (recordsFile());
    const auto& all = file.getAllProperties();
    for (const auto& key : all.getAllKeys())
    {
        const auto id = key.upToFirstOccurrenceOf ("/", false, false);
        const int score = all[key].getIntValue(), percent = key.fromLastOccurrenceOf ("/", false, false).getIntValue();
        if (auto& b = best[id]; score * percent > b.first * b.second)
            b = { score, percent };
    }

    for (const auto genre : theory::kPieceGenres)
        for (const auto& known : theory::pieceLibrary())
        {
            if (known.genre != genre)
                continue;
            PiecePicker::Piece p;
            p.id = known.id;
            p.title = loc (known.title);
            p.author = loc (known.author);
            p.genre = utf8 (theory::genreName (genre));
            // "Hans Leo Hassler (1564–1612), Johann Sebastian Bach (1685–1750)": those with dates are people.
            for (auto rest = p.author; rest.contains ("(1");)
            {
                const auto name = rest.upToFirstOccurrenceOf (" (", false, false).trim();
                if (juce::CharacterFunctions::isDigit (rest.fromFirstOccurrenceOf ("(", false, false)[0]))
                    p.composers.add (name);
                rest = rest.fromFirstOccurrenceOf ("), ", false, false);
            }
            if (const auto b = best.find (p.id); b != best.end())
                p.record = loc ("{0} % à ×{1}", b->second.first, decimal (juce::String (b->second.second / 100.0)));
            pieces.push_back (std::move (p));
        }
    picker.open (std::move (pieces), pieceId.isNotEmpty() ? pieceId : kSpacePrefix + juce::String (state.getCurrentSpace()));
}

void PracticeWidget::closePicker()
{
    picker.setVisible (false);
    grabKeyboardFocus();
}

void PracticeWidget::choosePiece (const juce::String& id)
{
    if (id.startsWith (kSpacePrefix))
    {
        pieceId.clear();
        state.openSpace (id.fromFirstOccurrenceOf (":", false, false).getIntValue()); // the whole application follows
    }
    else
    {
        pieceId = id;
    }
    refreshPieceButton();
    loadPiece();
}

void PracticeWidget::loadPiece()
{
    stop();
    run.reset();
    pieceIsStale = false;
    auto key = state.getKey();
    // The view and the timeline look at `piece`.
    if (const auto* found = theory::findLibraryPiece (pieceId.toStdString()))
    {
        const auto& chosen = *found;
        AppState page;
        page.setTuning (state.getTuning());
        page.setIntonation (state.getIntonation());
        page.openSpace (page.addSection (chosen.id, composition::libraryPieceContent (state, chosen)));
        piece = practicePieceOf (page);
        key = page.getKey();
    }
    else
    {
        piece = practicePieceOf (state);
    }

    keyNames.clear();
    const auto spelled = theory::SpelledKey::fromScale (key);
    for (int k = 0; k < 12; ++k)
        keyNames[k] = utf8 (spelled.spellDegree (theory::PitchClass::fromMidi (60 + k)).name());

    passageFrom = passageTo = startBar = 0;
    position = 0.0;
    view.setPiece (&piece);
    timeline.setPiece (&piece);
    refreshLooks();
    refreshControls();
    showInvitation();
}

double PracticeWidget::passageStart() const
{
    return isWholePiece() || piece.empty() ? 0.0 : piece.bars[static_cast<std::size_t> (passageFrom)];
}

double PracticeWidget::passageEnd() const
{
    return isWholePiece() || piece.empty() ? piece.length() : piece.bars[static_cast<std::size_t> (passageTo)];
}

double PracticeWidget::beatSeconds() const
{
    return piece.beats.size() > 1 ? piece.beats[1] - piece.beats[0] : 0.5;
}

//==============================================================================
void PracticeWidget::start (Mode wanted)
{
    stop();
    if (piece.empty())
        return;
    const double from = piece.bars[static_cast<std::size_t> (startBar)], to = passageEnd();
    fromTheTop = from <= passageStart() + practice::kTogether;
    const bool waits = waitToggle.getToggleState() && wanted == Mode::playing;
    run.reset();
    if (wanted == Mode::playing)
    {
        practice::Run::Settings settings;
        settings.hands = hands();
        settings.waits = waits;
        settings.exactOctave = octaveToggle.getToggleState();
        settings.from = from;
        // The last note of the piece may start right at its end, never after it.
        settings.to = isWholePiece() ? 1.0e9 : to;
        settings.tolerance = practice::toleranceSeconds (speed());
        run = std::make_unique<practice::Run> (piece.notes, settings);
        if (run->total() == 0)
        {
            run.reset();
            view.setMessage (loc ("Rien à jouer ici pour cette main"));
            refreshLooks();
            return;
        }
    }

    // One bar for nothing, shorter when it would last too long.
    const double beat = beatSeconds();
    const auto beatsPerBar = piece.bars.size() > 1 ? juce::jmax (1.0, std::round ((piece.bars[1] - piece.bars[0]) / beat)) : 4.0;
    const bool counts = wanted == Mode::playing && ! waits;
    const double lead = juce::jlimit (1.0 * speed(), (counts ? 4.0 : 1.5) * speed(), beatsPerBar * beat);

    sounds.clear();
    const auto within = [from, to] (double t) { return t > from - practice::kTogether && t < to - practice::kTogether; };
    const auto addDrum = [this] (double at, sound::Drum drum, float velocity)
    {
        Sound s;
        s.start = at;
        s.drum = drum;
        s.velocity = velocity;
        sounds.push_back (std::move (s));
    };
    if (counts)
    {
        for (int i = 1; i <= static_cast<int> (beatsPerBar) && i * beat <= lead + 1.0e-6; ++i)
            addDrum (from - i * beat, i == static_cast<int> (beatsPerBar) ? sound::Drum::clave : sound::Drum::rim, 0.8f);
        for (const double b : piece.beats)
            if (within (b) && clickToggle.getToggleState())
                addDrum (b, std::abs (b - piece.bars[static_cast<std::size_t> (piece.barAt (b))]) < practice::kTogether ? sound::Drum::clave : sound::Drum::rim, 0.45f);
    }
    if (wanted == Mode::listening || backingToggle.getToggleState())
    {
        for (const auto& n : piece.notes)
        {
            if (! within (n.start) || (wanted == Mode::playing && practice::plays (hands(), n.hand)))
                continue;
            Sound s;
            s.start = n.start;
            s.length = n.end - n.start;
            s.delay = n.rollDelay;
            s.notes = { n.pitch };
            s.cents = { n.cents };
            s.velocity = n.velocity * (wanted == Mode::playing ? 0.8f : 1.0f);
            sounds.push_back (std::move (s));
        }
        for (const auto& b : piece.backing)
            if (within (b.start))
                sounds.push_back ({ b.start, b.length, 0.0, b.notes, b.cents, b.velocity, b.strumUp, b.instrument, b.drum });
    }
    std::stable_sort (sounds.begin(), sounds.end(), [] (const Sound& a, const Sound& b) { return a.start < b.start; });
    nextSound = 0;

    mode = wanted;
    position = from - lead;
    lastTickMs = nowMs();
    catchUpTo = -1.0e9;
    slowest = speed();
    shownMissed = 0;
    feedback.clear();
    view.clearFlashes();
    view.setMessage ({});
    refreshControls();
    refreshLooks();
    repaint (feedbackArea);
}

void PracticeWidget::stop()
{
    if (mode == Mode::stopped)
        return;
    mode = Mode::stopped;
    stopAllNotes (*this);
    startBar = piece.barAt (juce::jmax (passageStart(), position));
    refreshControls();
    refreshKeys();
}

void PracticeWidget::finish()
{
    const bool wasPlaying = mode == Mode::playing;
    mode = Mode::stopped;
    startBar = isWholePiece() ? 0 : passageFrom;
    if (wasPlaying && run != nullptr)
    {
        run->advance (1.0e9);
        refreshLooks();
        feedback = resultText();
        feedbackColour = colours::text;
        const bool scored = ! run->getSettings().waits && run->anythingPlayed();
        const int score = juce::roundToInt (run->score());
        if (scored)
            feedback = loc ("Justesse : {0} %", score) + dot() + feedback;

        if (! run->anythingPlayed())
        {
            view.setMessage (loc ("Aucune note reçue"), loc ("Vérifie que le clavier MIDI est branché et activé dans les réglages, ou clique sur les touches."));
            refreshControls();
            refreshKeys();
            repaint (feedbackArea);
            return; // no loop without anybody
        }
        if (scored && isWholePiece() && fromTheTop)
        {
            const auto id = recordKey();
            int best = records.count (id) > 0 ? records[id] : -1;
            if (pieceId.isNotEmpty())
            {
                juce::PropertiesFile file (recordsFile());
                best = juce::jmax (best, file.getIntValue (id, -1));
                if (score > best)
                {
                    file.setValue (id, score);
                    file.saveIfNeeded();
                }
            }
            records[id] = juce::jmax (best, score);
            const auto details = resultText() + "\n"
                               + (best < 0       ? loc ("Premier score à {0} % de la vitesse", juce::roundToInt (slowest * 100.0))
                                  : score > best ? loc ("Nouveau record à {0} % de la vitesse (avant : {1} %)", juce::roundToInt (slowest * 100.0), best)
                                                 : loc ("Record à {0} % de la vitesse : {1} %", juce::roundToInt (slowest * 100.0), best));
            view.setMessage (loc ("Justesse : {0} %", score), details);
        }
        else
        {
            view.setMessage (scored ? loc ("Passage : {0} %", score) : loc ("Terminé"), resultText());
        }
    }
    else
    {
        showInvitation();
    }

    if (loopToggle.getToggleState())
    {
        const auto result = feedback;
        start (wasPlaying ? Mode::playing : Mode::listening);
        feedback = result; // of the go before
    }
    refreshControls();
    refreshKeys();
    repaint (feedbackArea);
}

void PracticeWidget::rewind()
{
    goToBar (isWholePiece() ? 0 : passageFrom);
}

void PracticeWidget::goToBar (int bar)
{
    if (piece.empty())
        return;
    const auto before = mode;
    stop();
    run.reset();
    startBar = juce::jlimit (0, juce::jmax (0, piece.numBars() - 1), bar);
    position = piece.bars[static_cast<std::size_t> (startBar)];
    if (before != Mode::stopped)
        start (before);
    else
        showInvitation();
    refreshLooks();
}

void PracticeWidget::setSpeed (double percent) { speedSlider.setValue (percent, juce::sendNotificationSync); }

void PracticeWidget::moveOn (double now)
{
    const double elapsed = juce::jlimit (0.0, 0.5, (now - lastTickMs) / 1000.0) * speed();
    lastTickMs = now;
    double next = position + elapsed;
    if (run != nullptr && run->getSettings().waits && mode == Mode::playing)
    {
        // Notes struck before they reach the keys: the blocks hurry to them.
        if (position < catchUpTo)
            next = juce::jmin (juce::jmax (next, position + kCatchUp * elapsed / juce::jmin (1.0, speed())), juce::jmax (next, catchUpTo));
        if (const auto limit = run->waitsAt())
            next = juce::jmin (next, juce::jmax (position, *limit));
    }
    position = next;
}

void PracticeWidget::scheduleSounds()
{
    double horizon = position + kLookAhead * speed();
    if (run != nullptr && mode == Mode::playing)
        if (const auto limit = run->waitsAt())
            horizon = juce::jmin (horizon, *limit - practice::kTogether);
    for (; nextSound < sounds.size() && sounds[nextSound].start < horizon; ++nextSound)
    {
        const auto& s = sounds[nextSound];
        const double delay = juce::jmax (0.0, (s.start - position) / speed()) + s.delay;
        if (s.drum)
            playDrum (*this, *s.drum, s.velocity, delay);
        else
            playNotes (*this, state, s.notes, s.instrument, s.velocity, delay, juce::jmax (0.05, s.length / speed() - s.delay), s.strumUp, s.cents);
    }
}

//==============================================================================
void PracticeWidget::readMidiInput()
{
    auto* processor = findProcessor (*this);
    if (processor == nullptr)
        return;
    for (const auto& n : processor->getNoteOnLog().readFrom (midiCursor))
        keyStruck (n.note, n.timeMs);
    held = processor->getHeldNotes();
}

void PracticeWidget::keyStruck (int key, double timeMs)
{
    const auto& tuning = state.getTuning();
    int pitch = tuning.isTwelveTet() ? key : tuning.convertNote (key, theory::Tuning());
    double length = 0.7;
    std::vector<double> cents;
    auto colour = colours::accent.interpolatedWith (juce::Colours::white, 0.4f);

    if (mode == Mode::playing && run != nullptr)
    {
        const double at = position + (timeMs - lastTickMs) / 1000.0 * speed();
        const auto strike = run->strike (key, at);
        if (strike.answer == practice::Run::Answer::right)
        {
            const auto& n = run->notes()[static_cast<std::size_t> (strike.note)];
            const auto& r = run->result (strike.note);
            length = juce::jlimit (0.25, 8.0, (n.end - n.start) / speed());
            if (n.key == key)
            {
                pitch = n.pitch;
                cents = { n.cents };
            }
            colour = practice_colours::correct;
            const bool inTime = r.quality >= 0.999;
            view.flash (key, inTime ? colour : colours::secondary, inTime ? juce::String() : r.offset < 0.0 ? loc ("tôt") : loc ("tard"));
            if (run->getSettings().waits)
                catchUpTo = juce::jmax (catchUpTo, n.start);
            refreshLooks();
        }
        else if (strike.answer == practice::Run::Answer::wrong)
        {
            colour = practice_colours::wrong;
            view.flash (key, colour);
        }
        if (run->anythingPlayed())
        {
            feedback = resultText();
            feedbackColour = colours::text;
            repaint (feedbackArea);
        }
    }
    struck[key] = colour;
    playNotes (*this, state, { pitch }, std::nullopt, 0.8f, 0.0, length, false, cents);
}

void PracticeWidget::timerCallback()
{
    if (pieceIsStale && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        loadPiece();

    readMidiInput(); // with the position of the last tick: keyStruck corrects it with the time of the key
    const double now = nowMs();
    std::erase_if (clicked, [now] (const auto& k) { return k.second <= now; });
    std::erase_if (struck, [this] (const auto& k) { return ! isDown (held, k.first) && clicked.count (k.first) == 0; });

    if (mode != Mode::stopped)
    {
        moveOn (now);
        scheduleSounds();
        if (run != nullptr)
        {
            run->advance (position - kKeyMargin * speed());
            if (const int missed = run->count (practice::Verdict::missed); missed != shownMissed)
            {
                shownMissed = missed;
                refreshLooks();
                if (run->anythingPlayed())
                {
                    feedback = resultText();
                    repaint (feedbackArea);
                }
            }
        }

        const double from = piece.bars[static_cast<std::size_t> (startBar)];
        if (mode == Mode::playing && ! waitToggle.getToggleState() && position < from)
        {
            // Count-in: beats left before the first one.
            const int left = static_cast<int> (std::ceil ((from - position) / beatSeconds() - 1.0e-6));
            view.setMessage (juce::String (left));
        }
        else
        {
            view.setMessage ({});
        }

        const double margin = mode == Mode::playing && ! waitToggle.getToggleState() ? run->getSettings().tolerance + 0.1 * speed() : 0.0;
        const bool done = position >= passageEnd() + margin && (run == nullptr || run->finished() || ! run->getSettings().waits);
        if (done)
            finish();
    }
    refreshKeys();
    timeline.setTime (juce::jmax (0.0, position));
    if (now - lastFrameMs > 100.0) // no signal from the screen
        frame();
}

void PracticeWidget::frame()
{
    if (! isTimerRunning() || picker.isVisible())
        return;
    // Where the piece is now, not at the last tick of the timer: the blocks go down evenly.
    lastFrameMs = nowMs();
    double shown = position;
    if (mode != Mode::stopped)
        shown += juce::jlimit (0.0, 0.05, (lastFrameMs - lastTickMs) / 1000.0) * speed();
    if (mode == Mode::playing && run != nullptr)
        if (const auto limit = run->waitsAt())
            shown = juce::jmin (shown, juce::jmax (position, *limit));
    view.setTime (shown);
    view.repaint();
}

//==============================================================================
void PracticeWidget::refreshControls()
{
    startButton.setButtonText (mode == Mode::stopped ? loc ("Démarrer") : loc ("Arrêter"));
    startButton.setEnabled (! piece.empty() || mode != Mode::stopped);
    listenButton.setEnabled (! piece.empty());
    rewindButton.setEnabled (! piece.empty());
    clickToggle.setEnabled (! waitToggle.getToggleState());
    for (std::size_t i = 0; i < speedButtons.size(); ++i)
        speedButtons[i]->setToggleState (std::abs (speedSlider.getValue() - kSpeeds[i]) < 0.5, juce::dontSendNotification);
    repaint (tempoArea);
}

void PracticeWidget::refreshLooks()
{
    using Look = FallingNotesView::NoteLook;
    std::vector<Look> looks;
    for (int i = 0; i < static_cast<int> (piece.notes.size()); ++i)
    {
        if (mode == Mode::listening)
        {
            looks.push_back (Look::normal);
            continue;
        }
        if (run == nullptr)
        {
            looks.push_back (practice::plays (hands(), piece.notes[static_cast<std::size_t> (i)].hand) ? Look::normal : Look::muted);
            continue;
        }
        switch (run->result (i).verdict)
        {
            case practice::Verdict::notAsked: looks.push_back (Look::muted); break;
            case practice::Verdict::pending:  looks.push_back (Look::normal); break;
            case practice::Verdict::hit:      looks.push_back (Look::correct); break;
            case practice::Verdict::missed:   looks.push_back (Look::missed); break;
        }
    }
    timeline.setLooks (looks);
    view.setLooks (std::move (looks));
}

void PracticeWidget::refreshKeys()
{
    std::map<int, juce::Colour> lit, wanted;
    // What the application plays.
    if (mode != Mode::stopped && (mode == Mode::listening || backingToggle.getToggleState()))
    {
        // While the piece waits, the other hand waits too.
        const auto limit = mode == Mode::playing && run != nullptr ? run->waitsAt() : std::nullopt;
        for (const auto& n : piece.notes)
        {
            if (n.start > position || (limit && n.start > *limit - practice::kTogether))
                break;
            if (n.end > position && (mode == Mode::listening || ! practice::plays (hands(), n.hand)))
                lit[n.key] = practice_colours::of (n.hand).withMultipliedSaturation (mode == Mode::listening ? 1.0f : 0.5f);
        }
    }
    for (int key = 0; key < 128; ++key)
        if (isDown (held, key))
            lit[key] = colours::accent.interpolatedWith (juce::Colours::white, 0.4f);
    for (const auto& [key, colour] : struck)
        lit[key] = colour;

    if (mode == Mode::playing && run != nullptr)
        if (const auto at = run->waitsAt(); at && position >= *at - practice::kTogether)
            for (const int i : run->expected())
            {
                const auto& n = run->notes()[static_cast<std::size_t> (i)];
                wanted[n.key] = practice_colours::of (n.hand);
            }
    view.setKeyColours (std::move (lit));
    view.setKeysToStrike (std::move (wanted));
}

void PracticeWidget::showInvitation()
{
    if (piece.empty())
        view.setMessage (loc ("Rien à jouer pour l'instant"),
                         loc ("Écris des accords ou une mélodie dans Composition, ou choisis un morceau de la bibliothèque dans la liste en haut."));
    else
        view.setMessage (loc ("Espace pour démarrer"),
                         waitToggle.getToggleState() ? loc ("Joue les notes quand les blocs touchent le clavier : le morceau attend les bonnes touches.")
                                                     : loc ("Joue les notes quand les blocs touchent le clavier. Du début à la fin, le morceau donne un score de justesse."));
    feedback.clear();
    repaint (feedbackArea);
}

juce::String PracticeWidget::resultText() const
{
    if (run == nullptr)
        return {};
    const int hit = run->count (practice::Verdict::hit), missed = run->count (practice::Verdict::missed), wrong = run->wrongKeys();
    juce::StringArray parts;
    if (run->getSettings().waits)
        parts.add (loc ("{0} / {1} du premier coup", juce::String (run->cleanCount()), juce::String (run->total())));
    else
        parts.add (loc ("{0} / {1} notes justes", juce::String (hit), juce::String (run->total())));
    if (missed > 0)
        parts.add (i18n::isPlural (missed) ? loc ("{0} manquées", missed) : loc ("{0} manquée", missed));
    if (wrong > 0)
        parts.add (i18n::isPlural (wrong) ? loc ("{0} fausses touches", wrong) : loc ("{0} fausse touche", wrong));
    if (! run->getSettings().waits && hit > 0)
        if (const int offset = juce::roundToInt (run->meanOffset() / speed() * 1000.0); std::abs (offset) >= 15)
            parts.add (loc ("en moyenne {0}{1}", juce::String (std::abs (offset)), offset > 0 ? loc (" ms en retard") : loc (" ms en avance")));
    return parts.joinIntoString (dot());
}

juce::String PracticeWidget::recordKey() const
{
    // An open space has no lasting identity: its scores are those of the session.
    const auto id = pieceId.isNotEmpty() ? pieceId : "space-" + juce::String (state.getCurrentSpace());
    return id + "/" + juce::String (handsBox.getSelectedId()) + "/" + juce::String (juce::roundToInt (slowest * 100.0));
}

//==============================================================================
void PracticeWidget::resized()
{
    auto area = getLocalBounds().reduced (8, 6);
    constexpr int rowHeight = 26, gap = 6;
    const auto widthOf = [] (const juce::String& text, int margin)
    {
        return juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.0f), text) + margin;
    };

    auto row = area.removeFromTop (rowHeight);
    soundBox.setBounds (row.removeFromRight (112));
    row.removeFromRight (gap);
    const int startWidth = juce::jmax (widthOf (loc ("Démarrer"), 24), widthOf (loc ("Arrêter"), 24));
    const int listenWidth = widthOf (listenButton.getButtonText(), 24), rewindWidth = widthOf (rewindButton.getButtonText(), 24);
    pieceButton.setBounds (row.removeFromLeft (juce::jlimit (120, 340, row.getWidth() - startWidth - listenWidth - rewindWidth - 3 * gap)));
    for (auto [button, width] : { std::pair { &startButton, startWidth }, std::pair { &listenButton, listenWidth }, std::pair { &rewindButton, rewindWidth } })
    {
        row.removeFromLeft (gap);
        button->setBounds (row.removeFromLeft (width));
    }

    area.removeFromTop (5);
    row = area.removeFromTop (rowHeight);
    speedCaption = row.removeFromLeft (widthOf (loc ("Vitesse"), 8));
    for (auto& b : speedButtons)
    {
        b->setBounds (row.removeFromLeft (46));
        row.removeFromLeft (3);
    }
    handsBox.setBounds (row.removeFromRight (juce::jmin (140, row.getWidth() / 3)));
    row.removeFromRight (gap);
    speedSlider.setBounds (row.removeFromLeft (juce::jmin (230, row.getWidth() - 74)));
    row.removeFromLeft (gap);
    tempoArea = row.removeFromLeft (76);

    area.removeFromTop (3);
    row = area.removeFromTop (24);
    for (auto* t : { &waitToggle, &backingToggle, &clickToggle, &loopToggle, &namesToggle, &octaveToggle })
    {
        const int width = widthOf (t->getButtonText(), 32);
        if (width > row.getWidth())
            row = area.removeFromTop (24);
        t->setBounds (row.removeFromLeft (width));
    }

    area.removeFromTop (3);
    timeline.setBounds (area.removeFromTop (juce::jlimit (30, 46, area.getHeight() / 9)));
    feedbackArea = area.removeFromTop (22);
    view.setBounds (area);
    picker.setBounds (getLocalBounds().reduced (8, 6).withTrimmedTop (rowHeight + 5));
}

void PracticeWidget::mouseDown (const juce::MouseEvent&) { grabKeyboardFocus(); }

bool PracticeWidget::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        startButton.onClick();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        rewind();
        return true;
    }
    return false;
}

void PracticeWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (loc ("Vitesse"), speedCaption, juce::Justification::centredLeft);
    if (! piece.empty())
        g.drawFittedText (juce::String (juce::roundToInt (60.0 / beatSeconds() * speed())) + loc (" bpm"), tempoArea, juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (feedbackColour);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawFittedText (feedback, feedbackArea.reduced (2, 0), juce::Justification::centredLeft, 1, 0.7f);
}

} // namespace mbox
