#include "SightReadingWidget.h"

#include "../PluginProcessor.h"

#include <mbox/theory/NoteNaming.h>

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace reading = theory::reading;

namespace
{
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    const juce::Colour kRight { 0xff81c784 };
    const juce::Colour kWrong { 0xffe57373 };

    constexpr double kWindowMs = 140.0;       // a note counts as in time up to this far from the beat
    constexpr double kNoticeableMs = 60.0;    // further than this, "tôt" / "tard" is written
    constexpr double kNextDelayMs = 1800.0;   // before the automatic next score
    constexpr int kMistakesBeforeKeyShown = 3;

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
} // namespace

//==============================================================================
SightReadingWidget::ChoiceButton::ChoiceButton (const juce::String& name, const juce::String& tip, int radioGroup)
    : juce::Button (name)
{
    setButtonText (name);
    setTooltip (tip);
    setClickingTogglesState (true);
    setRadioGroupId (radioGroup, juce::dontSendNotification);
    setWantsKeyboardFocus (false);
}

void SightReadingWidget::ChoiceButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = getToggleState();
    if (on || highlighted)
    {
        g.setColour (on ? colours::accent.withAlpha (0.22f) : colours::dim.withAlpha (0.5f));
        g.fillRoundedRectangle (area, 4.0f);
    }
    if (on)
    {
        g.setColour (colours::accent);
        g.fillRoundedRectangle (area.withWidth (3.0f), 1.5f);
    }
    g.setColour ((on ? colours::text : colours::text.withAlpha (0.75f)).withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    g.setFont (font (juce::jmin (14.0f, area.getHeight() * 0.7f), on));
    g.drawFittedText (getButtonText(), getLocalBounds().reduced (10, 0), juce::Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
SightReadingWidget::SightReadingWidget (AppState& s) : Widget (s)
{
    setWantsKeyboardFocus (true);

    for (const auto e : reading::kExercises)
    {
        auto& b = *exerciseButtons.emplace_back (std::make_unique<ChoiceButton> (utf8 (reading::exerciseName (e)),
                                                                                 utf8 (reading::exerciseDescription (e)), 1));
        b.setToggleState (e == exercise, juce::dontSendNotification);
        b.onClick = [this, e, &b]
        {
            if (b.getToggleState() && std::exchange (exercise, e) != e)
                settingsChanged();
        };
        addAndMakeVisible (b);
    }
    for (int l = 1; l <= reading::kNumLevels; ++l)
    {
        auto& b = *levelButtons.emplace_back (std::make_unique<ChoiceButton> (juce::String (l) + ". " + utf8 (reading::levelName (l)), juce::String(), 2));
        b.setToggleState (l == level, juce::dontSendNotification);
        b.onClick = [this, l, &b]
        {
            if (b.getToggleState() && std::exchange (level, l) != l)
                settingsChanged();
        };
        addAndMakeVisible (b);
    }
    for (const auto c : reading::kClefs)
    {
        auto& b = *clefButtons.emplace_back (std::make_unique<ChoiceButton> (utf8 (reading::clefName (c)),
                                                                             utf8 (reading::clefDescription (c)), 3));
        b.setToggleState (c == clef, juce::dontSendNotification);
        b.onClick = [this, c, &b]
        {
            if (b.getToggleState() && std::exchange (clef, c) != c)
                settingsChanged();
        };
        addAndMakeVisible (b);
    }

    startButton.onClick = [this]
    {
        if (! isTimed())
            restart();
        else if (timedRunning)
            stopTimedRun();
        else
            startTimedRun();
    };
    listenButton.setTooltip (loc ("Joue la partition, pour vérifier ou pour l'entendre avant de la lire"));
    listenButton.onClick = [this] { listen(); };
    nextButton.setTooltip (loc ("Une autre partition avec les mêmes réglages (Entrée)"));
    nextButton.onClick = [this] { newScore(); };
    resetButton.setTooltip (loc ("Efface le score de cet exercice dans cette clé, et les notes à revoir"));
    resetButton.onClick = [this]
    {
        currentStats().reset();
        repaint();
    };

    autoNextToggle.setToggleState (true, juce::dontSendNotification);
    autoNextToggle.setTooltip (loc ("Passe tout seul à une nouvelle partition quand celle-ci est finie ; au métronome, elle démarre aussitôt"));
    autoNextToggle.onClick = [this] { nextScoreMs = 0.0; };

    octaveToggle.setToggleState (true, juce::dontSendNotification);
    octaveToggle.setTooltip (loc ("Coché : la note doit être jouée à la hauteur écrite (do central = do 4). Décoché : n'importe quelle octave convient, "
                                  "pratique avec un petit clavier."));
    octaveToggle.onClick = [this] { restart(); };

    keyBox.addItem (loc ("Armure : du niveau"), keyOfLevel);
    keyBox.addItem (loc ("Armure : de l'appli"), keyOfApp);
    keyBox.setSelectedId (keyOfLevel, juce::dontSendNotification);
    keyBox.setTooltip (loc ("L'armure est l'ensemble des dièses ou bémols écrits après la clé, valables pour toute la partition. Du niveau : une tonalité "
                            "au hasard, plus ou moins chargée selon le niveau. De l'appli : la tonalité choisie dans l'en-tête."));
    keyBox.onChange = [this] { settingsChanged(); };

    helpBox.addItem (loc ("Aide : aucune"), helpNever);
    helpBox.addItem (loc ("Aide : après une erreur"), helpAfterMistake);
    helpBox.addItem (loc ("Aide : noms affichés"), helpAlways);
    helpBox.setSelectedId (helpAfterMistake, juce::dontSendNotification);
    helpBox.setTooltip (loc ("Le nom des notes sous la portée (C D E ou Do Ré Mi, selon l'en-tête). Après une erreur : seulement le nom de la note ratée, "
                             "et la touche s'allume sur le clavier au bout de trois erreurs."));
    helpBox.onChange = [this]
    {
        refreshLooks();
        refreshPiano();
    };

    tempoSlider.setRange (40.0, 140.0, 1.0);
    tempoSlider.setValue (60.0, juce::dontSendNotification);
    tempoSlider.setTextValueSuffix (loc (" bpm"));
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    tempoSlider.setTooltip (loc ("Tempo du métronome, en noires par minute"));
    tempoSlider.onValueChange = [this]
    {
        if (timedRunning)
            stopTimedRun();
    };

    soundBox.setTooltip (loc ("Son des touches et du métronome. Muet : seulement le curseur, si le clavier a déjà son propre son."));

    for (auto* c : std::initializer_list<juce::Component*> { &startButton, &listenButton, &nextButton, &resetButton, &autoNextToggle,
                                                             &octaveToggle, &keyBox, &helpBox, &tempoSlider, &soundBox, &scoreView, &piano })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (*c);
    }

    piano.onKeyClicked = [this] (int key)
    {
        clickedKeys[key] = nowMs() + 250.0;
        keyStruck (key, nowMs());
        refreshPiano();
    };

    settingsChanged();
}

SightReadingWidget::~SightReadingWidget() { stopTimer(); }

void SightReadingWidget::visibilityChanged() { parentHierarchyChanged(); }

void SightReadingWidget::parentHierarchyChanged()
{
    if (isShowing())
    {
        if (! isTimerRunning())
        {
            // What was played on another tab is not an answer.
            if (auto* processor = findProcessor (*this))
                midiCursor = processor->getNoteOnLog().end();
            startTimerHz (60);
        }
    }
    else
    {
        stopTimer();
        nextScoreMs = 0.0;
        if (timedRunning)
            stopTimedRun();
    }
}

//==============================================================================
reading::Settings SightReadingWidget::currentSettings() const
{
    reading::Settings s;
    s.exercise = exercise;
    s.clef = clef;
    s.level = level;
    if (keyBox.getSelectedId() == keyOfApp)
        s.key = theory::SpelledKey::fromScale (state.getKey());
    return s;
}

theory::ear::Stats& SightReadingWidget::currentStats()
{
    const int clefId = exercise == reading::Exercise::rhythm ? -1 : static_cast<int> (clef);
    return stats[{ static_cast<int> (exercise), clefId }];
}

void SightReadingWidget::settingsChanged()
{
    updateTooltips();
    newScore();
}

void SightReadingWidget::updateTooltips()
{
    for (int l = 1; l <= reading::kNumLevels; ++l)
        levelButtons[static_cast<std::size_t> (l - 1)]->setTooltip (utf8 (reading::levelDescription (exercise, l)));
}

void SightReadingWidget::newScore()
{
    if (timedRunning)
        stopTimedRun();
    score = reading::makeScore (currentSettings(), rng, &currentStats());
    scoreView.setScore (score);

    // The drawn keyboard covers what the level can ask, on whole octaves.
    int low = 127, high = 0;
    for (const auto c : score.staves)
    {
        const auto [first, last] = reading::rangeOf (c, level);
        const auto keyOf = [] (int diatonic)
        {
            return theory::SpelledNote { { theory::letterAt (diatonic), 0 }, diatonic / theory::kNumLetters }.midi();
        };
        low = juce::jmin (low, keyOf (first));
        high = juce::jmax (high, keyOf (last));
    }
    for (const auto& e : score.events)
        for (const auto& n : e.notes)
        {
            low = juce::jmin (low, n.midi());
            high = juce::jmax (high, n.midi());
        }
    low = low / 12 * 12;
    high = high / 12 * 12 + 11;
    while (high - low < 35)
    {
        if (60 - low < high - 60)
            low -= 12;
        else
            high += 12;
    }
    piano.setRange (12, low, high);
    restart();
}

void SightReadingWidget::restart()
{
    if (timedRunning)
        stopTimedRun();
    nextScoreMs = 0.0;
    anythingPlayed = false;
    timedRun.reset();
    stepRun.reset();
    if (! isTimed())
        stepRun.emplace (score, octaveToggle.getToggleState());
    feedbackColour = colours::textDim;
    if (exercise == reading::Exercise::rhythm)
        feedback = loc ("« Démarrer » (Espace), une mesure pour rien, puis joue le rythme sur n'importe quelle touche.");
    else if (isTimed())
        feedback = loc ("« Démarrer » (Espace), une mesure pour rien, puis joue la mélodie en mesure.");
    else
        feedback = loc ("Joue la partition au clavier MIDI, ou clique sur les touches.");
    updateControls();
    refreshLooks();
    refreshPiano();
    repaint();
}

void SightReadingWidget::updateControls()
{
    startButton.setButtonText (! isTimed() ? loc ("Recommencer") : timedRunning ? loc ("Arrêter") : loc ("Démarrer"));
    startButton.setTooltip (isTimed() ? loc ("Lance le métronome : une mesure pour rien, puis la partition (Espace)")
                                      : loc ("Reprend cette partition depuis le début (Espace)"));
    const bool pitches = exercise != reading::Exercise::rhythm;
    for (auto& b : clefButtons)
        b->setEnabled (pitches);
    keyBox.setEnabled (pitches);
    helpBox.setEnabled (pitches);
    octaveToggle.setEnabled (pitches);
    tempoSlider.setEnabled (isTimed());
}

//==============================================================================
double SightReadingWidget::msPerTick() const
{
    // At one's own pace the tempo only serves "Écouter".
    const double tempo = isTimed() ? tempoSlider.getValue() : 100.0;
    return 60000.0 / (tempo * theory::kTicksPerQuarter);
}

double SightReadingWidget::tickAt (double timeMs) const
{
    return (timeMs - startMs) / msPerTick() - score.meter.barTicks();
}

void SightReadingWidget::startTimedRun()
{
    restart();
    stopAllNotes (*this);
    timedRun.emplace (score, kWindowMs / msPerTick(), octaveToggle.getToggleState());
    timedRunning = true;
    constexpr double leadMs = 150.0;
    startMs = nowMs() + leadMs;

    const int beatTicks = score.meter.beatTicks(), beatsPerBar = score.meter.beatsPerBar();
    for (int beat = 0; beat < (score.bars + 1) * beatsPerBar; ++beat)
        playDrum (*this, beat % beatsPerBar == 0 ? sound::Drum::clave : sound::Drum::rim, beat < beatsPerBar ? 0.8f : 0.5f,
                  (leadMs + beat * beatTicks * msPerTick()) / 1000.0);
    updateControls();
    refreshLooks();
    refreshPiano();
}

void SightReadingWidget::stopTimedRun()
{
    timedRunning = false;
    timedRun.reset();
    stopAllNotes (*this);
    scoreView.setCursor (std::nullopt);
    feedback = loc ("Arrêté : cette lecture ne compte pas dans le score.");
    feedbackColour = colours::textDim;
    updateControls();
    refreshLooks();
    refreshPiano();
    repaint();
}

void SightReadingWidget::finishTimedRun()
{
    timedRunning = false;
    timedRun->advance (1.0e9);
    scoreView.setCursor (std::nullopt);

    int wrong = 0, missed = 0;
    for (std::size_t i = 0; i < score.events.size(); ++i)
    {
        const auto& e = score.events[i];
        if (e.isRest())
            continue;
        const auto verdict = timedRun->result (static_cast<int> (i)).verdict;
        wrong += verdict == reading::Verdict::wrongNote ? 1 : 0;
        missed += verdict == reading::Verdict::missed ? 1 : 0;
        if (anythingPlayed)
        {
            const auto id = reading::positionId (e.notes.front().diatonicIndex());
            currentStats().record (id, verdict == reading::Verdict::correct ? id : std::string());
        }
    }

    if (! anythingPlayed)
    {
        feedback = loc ("Aucune note reçue : cette lecture ne compte pas. Vérifie que ton clavier MIDI est bien activé.");
        feedbackColour = colours::secondary;
    }
    else
    {
        juce::StringArray parts;
        parts.add (loc ("{0} / {1} en place", juce::String (timedRun->correctCount()), juce::String (score.numNotes())));
        if (wrong > 0)
            parts.add (juce::String (wrong) + (i18n::isPlural (wrong) ? loc (" fausses", wrong) : loc (" fausse")));
        if (missed > 0)
            parts.add (juce::String (missed) + (i18n::isPlural (missed) ? loc (" manquées", missed) : loc (" manquée")));
        if (timedRun->extraNotes() > 0)
            parts.add (loc ("{0} en trop", juce::String (timedRun->extraNotes())));
        const int offset = juce::roundToInt (timedRun->meanOffset() * msPerTick());
        if (timedRun->correctCount() > 0 && std::abs (offset) >= 10)
            parts.add (loc ("en moyenne {0}{1}", juce::String (std::abs (offset)), offset > 0 ? loc (" ms en retard") : loc (" ms en avance")));
        feedback = parts.joinIntoString (u8 (" · "));
        const bool perfect = timedRun->correctCount() == score.numNotes() && timedRun->extraNotes() == 0;
        feedbackColour = perfect ? kRight : colours::text;
        if (autoNextToggle.getToggleState())
            nextScoreMs = nowMs() + 2.0 * kNextDelayMs; // time to look at the result
    }
    updateControls();
    refreshLooks();
    refreshPiano();
    repaint();
}

void SightReadingWidget::listen()
{
    if (timedRunning)
        stopTimedRun();
    stopAllNotes (*this);
    nextScoreMs = 0.0;
    for (const auto& e : score.events)
    {
        if (e.isRest())
            continue;
        const double delay = e.start * msPerTick() / 1000.0, length = e.length * msPerTick() / 1000.0;
        if (score.anyPitch())
        {
            playDrum (*this, sound::Drum::clave, 0.8f, delay);
            continue;
        }
        std::vector<int> notes;
        for (const auto& n : e.notes)
            notes.push_back (noteOfKey (n.midi()));
        playNotes (*this, state, notes, std::nullopt, 0.8f, delay, length);
    }
}

//==============================================================================
int SightReadingWidget::noteOfKey (int midiNote) const
{
    const auto& tuning = state.getTuning();
    return tuning.isTwelveTet() ? midiNote : tuning.convertNote (midiNote, theory::Tuning());
}

void SightReadingWidget::playKey (int midiNote)
{
    playNotes (*this, state, { noteOfKey (midiNote) }, std::nullopt, 0.8f, 0.0, 0.7);
}

void SightReadingWidget::readMidiInput()
{
    auto* processor = findProcessor (*this);
    if (processor == nullptr)
        return;
    for (const auto& n : processor->getNoteOnLog().readFrom (midiCursor))
        keyStruck (n.note, n.timeMs);
    if (const auto held = processor->getHeldNotes(); held != shownHeld)
    {
        shownHeld = held;
        refreshPiano();
    }
}

void SightReadingWidget::keyStruck (int midiNote, double timeMs)
{
    playKey (midiNote);

    if (timedRunning)
    {
        const double tick = tickAt (timeMs);
        // Trying a key during the count-in is not a mistake.
        if (tick >= -kWindowMs / msPerTick())
        {
            anythingPlayed = true;
            timedRun->play (midiNote, tick);
            refreshLooks();
        }
        return;
    }
    if (! stepRun || stepRun->finished())
        return;

    if (! std::exchange (anythingPlayed, true))
        startMs = timeMs;
    const int event = stepRun->current();
    const auto outcome = stepRun->play (midiNote);
    if (outcome.eventDone)
    {
        const auto id = reading::positionId (score.events[static_cast<std::size_t> (event)].notes.front().diatonicIndex());
        currentStats().record (id, stepRun->mistakes (event) == 0 ? id : std::string());
    }
    if (outcome.finished)
    {
        const int total = score.numNotes(), right = stepRun->correctCount();
        feedback = loc ("{0} / {1} du premier coup", juce::String (right), juce::String (total));
        // Between the first and the last key: total - 1 moves.
        if (const double minutes = (timeMs - startMs) / 60000.0; minutes > 0.0 && total > 1)
            feedback << u8 (" · ") << juce::roundToInt ((total - 1) / minutes)
                     << (exercise == reading::Exercise::notes ? loc (" notes par minute")
                         : exercise == reading::Exercise::chords ? loc (" accords par minute") : loc (" intervalles par minute"));
        feedbackColour = right == total ? kRight : colours::text;
        if (autoNextToggle.getToggleState())
            nextScoreMs = nowMs() + kNextDelayMs;
        else
            feedback << loc (". Entrée : nouvelle partition");
    }
    refreshLooks();
    refreshPiano();
    repaint();
}

void SightReadingWidget::timerCallback()
{
    readMidiInput();

    const double now = nowMs();
    bool released = false;
    for (auto it = clickedKeys.begin(); it != clickedKeys.end();)
    {
        const bool over = it->second <= now;
        released = released || over;
        it = over ? clickedKeys.erase (it) : std::next (it);
    }
    if (released)
        refreshPiano();

    if (timedRunning)
    {
        const double tick = tickAt (now);
        const int beatTicks = score.meter.beatTicks();
        if (tick < 0.0)
        {
            // Count-in: the number of the beat.
            const int beat = juce::jlimit (1, score.meter.beatsPerBar(),
                                           static_cast<int> (std::floor ((tick + score.meter.barTicks()) / beatTicks)) + 1);
            const auto text = loc ("Une mesure pour rien : {0}", juce::String (beat));
            if (std::exchange (feedback, text) != text)
            {
                feedbackColour = colours::secondary;
                repaint (feedbackArea);
            }
        }
        else if (feedback.isNotEmpty())
        {
            feedback.clear();
            repaint (feedbackArea);
        }
        scoreView.setCursor (juce::jmax (0.0, tick));

        // A key takes up to one timer period to get here: leave it some margin before calling a note missed.
        const auto numMissed = [this]
        {
            int count = 0;
            for (int i = 0; i < static_cast<int> (score.events.size()); ++i)
                count += timedRun->result (i).verdict == reading::Verdict::missed ? 1 : 0;
            return count;
        };
        const int before = numMissed();
        timedRun->advance (tick - 40.0 / msPerTick());
        if (numMissed() != before)
            refreshLooks();
        if (tick >= score.lengthTicks())
            finishTimedRun();
        return;
    }

    if (nextScoreMs > 0.0 && now >= nextScoreMs)
    {
        const bool wasTimed = isTimed();
        newScore();
        if (wasTimed)
            startTimedRun();
    }
}

void SightReadingWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::keyChanged) != 0 && keyBox.getSelectedId() == keyOfApp)
        newScore();
    if ((changes & AppState::notationChanged) != 0)
    {
        refreshPiano();
        refreshLooks();
        repaint();
    }
}

//==============================================================================
void SightReadingWidget::refreshLooks()
{
    const int help = helpBox.getSelectedId();
    std::vector<ReadingScoreView::EventLook> looks;
    for (int i = 0; i < static_cast<int> (score.events.size()); ++i)
    {
        ReadingScoreView::EventLook look;
        look.colour = colours::text;
        look.showNames = help == helpAlways;
        if (score.events[static_cast<std::size_t> (i)].isRest())
        {
            looks.push_back (std::move (look));
            continue;
        }
        if (stepRun)
        {
            const bool missed = stepRun->mistakes (i) > 0;
            if (i < stepRun->current())
                look.colour = missed ? colours::secondary : kRight;
            else if (i == stepRun->current())
            {
                look.colour = colours::accent;
                for (int n = 0; n < static_cast<int> (score.events[static_cast<std::size_t> (i)].notes.size()); ++n)
                    look.noteColours.push_back (stepRun->isStruck (n) ? kRight : colours::accent);
                look.wrongKey = stepRun->lastWrong();
            }
            look.showNames = look.showNames || (missed && help == helpAfterMistake);
        }
        else if (timedRun)
        {
            const auto& r = timedRun->result (i);
            const double ms = r.offset * msPerTick();
            switch (r.verdict)
            {
                case reading::Verdict::pending: break;
                case reading::Verdict::correct:
                    look.colour = kRight;
                    if (std::abs (ms) > kNoticeableMs)
                    {
                        look.colour = colours::secondary;
                        look.remark = ms < 0.0 ? loc ("tôt") : loc ("tard");
                    }
                    break;
                case reading::Verdict::wrongNote:
                case reading::Verdict::missed:
                    look.colour = kWrong;
                    look.showNames = look.showNames || help == helpAfterMistake;
                    break;
            }
        }
        looks.push_back (std::move (look));
    }
    scoreView.setCurrentEvent (stepRun && ! stepRun->finished() ? stepRun->current() : -1);
    scoreView.setLooks (std::move (looks));
}

void SightReadingWidget::refreshPiano()
{
    instrument_ui::Snapshot snapshot;
    snapshot.stepsPerOctave = 12;
    for (int n = 0; n < 128; ++n)
        if ((shownHeld[static_cast<std::size_t> (n / 64)] >> (n % 64)) & 1)
            snapshot.held.insert (n);
    for (const auto& [key, until] : clickedKeys)
        snapshot.held.insert (key);

    if (stepRun && ! stepRun->finished() && helpBox.getSelectedId() != helpNever
        && stepRun->mistakes (stepRun->current()) >= kMistakesBeforeKeyShown)
        for (const auto& n : score.events[static_cast<std::size_t> (stepRun->current())].notes)
            snapshot.manual.insert (n.midi());

    snapshot.nameOf = [key = score.key] (int pitch)
    {
        return utf8 (key.spellDegree (theory::PitchClass::fromMidi (pitch)).name());
    };
    piano.setSnapshot (snapshot);
}

//==============================================================================
juce::String SightReadingWidget::keyName() const
{
    const char* mode = "";
    switch (score.key.modeFifths)
    {
        case 0:  mode = tr (" majeur"); break;
        case -3: mode = tr (" mineur"); break;
        case -2: mode = tr (" dorien"); break;
        case -4: mode = tr (" phrygien"); break;
        case 1:  mode = tr (" lydien"); break;
        case -1: mode = tr (" mixolydien"); break;
        case -5: mode = tr (" locrien"); break;
        default: break;
    }
    return utf8 (score.key.tonic.name()) + u8 (mode);
}

juce::String SightReadingWidget::headline() const
{
    juce::StringArray parts { utf8 (reading::exerciseName (exercise)), utf8 (reading::levelName (level)) };
    if (exercise != reading::Exercise::rhythm)
    {
        parts.add (utf8 (reading::clefName (score.staves.size() > 1 ? reading::Clef::grand : score.staves.front())));
        parts.add (keyName());
    }
    if (isTimed())
        parts.add (utf8 (score.meter.text()));
    return parts.joinIntoString (u8 (" · "));
}

juce::String SightReadingWidget::sessionText()
{
    const auto& st = currentStats();
    if (st.total() == 0)
        return loc ("Score : rien de joué pour l'instant");
    juce::String text = loc ("Score : {0} / {1} ({2} %) · série {3} · record {4}", juce::String (st.correct()), juce::String (st.total()), juce::String (juce::roundToInt (100.0 * st.correct() / st.total())), juce::String (st.streak()), juce::String (st.bestStreak()));
    if (exercise != reading::Exercise::notes)
        return text;

    // The positions most often misread.
    std::vector<std::pair<double, int>> toReview;
    for (int p = 0; p < 9 * theory::kNumLetters; ++p)
        if (const auto e = st.entry (reading::positionId (p)); e.attempts > e.correct)
            toReview.emplace_back (static_cast<double> (e.attempts - e.correct) / e.attempts, p);
    std::stable_sort (toReview.begin(), toReview.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });
    juce::StringArray names;
    for (std::size_t i = 0; i < juce::jmin<std::size_t> (4, toReview.size()); ++i)
    {
        const int p = toReview[i].second;
        names.add (utf8 (theory::letterName (p % theory::kNumLetters)) + juce::String (p / theory::kNumLetters));
    }
    if (! names.isEmpty())
        text << loc (" · à revoir : {0}", names.joinIntoString (", "));
    return text;
}

//==============================================================================
void SightReadingWidget::resized()
{
    auto area = getLocalBounds().reduced (8, 6);

    // Menu on the left: three groups of choices.
    menuArea = area.removeFromLeft (164);
    area.removeFromLeft (8);
    captions.clear();
    auto menu = menuArea.reduced (6, 4);
    const int numRows = static_cast<int> (exerciseButtons.size() + levelButtons.size() + clefButtons.size());
    constexpr int captionHeight = 17, groupGap = 5;
    const int rowHeight = juce::jlimit (15, 25, (menu.getHeight() - 3 * captionHeight - 2 * groupGap) / numRows);
    const auto layGroup = [&] (const char* caption, std::vector<std::unique_ptr<ChoiceButton>>& buttons)
    {
        captions.emplace_back (u8 (caption), menu.removeFromTop (captionHeight));
        for (auto& b : buttons)
            b->setBounds (menu.removeFromTop (rowHeight).reduced (0, 1));
        menu.removeFromTop (groupGap);
    };
    layGroup (tr ("Exercice"), exerciseButtons);
    layGroup (tr ("Niveau"), levelButtons);
    layGroup (tr ("Clé"), clefButtons);

    // Two rows of controls.
    auto row = area.removeFromTop (26);
    startButton.setBounds (row.removeFromLeft (102));
    row.removeFromLeft (6);
    listenButton.setBounds (row.removeFromLeft (76));
    row.removeFromLeft (6);
    nextButton.setBounds (row.removeFromLeft (82));
    row.removeFromLeft (8);
    soundBox.setBounds (row.removeFromRight (104));
    row.removeFromRight (6);
    autoNextToggle.setBounds (row.removeFromLeft (juce::jmin (122, row.getWidth())));

    area.removeFromTop (5);
    row = area.removeFromTop (26);
    keyBox.setBounds (row.removeFromLeft (juce::jmin (156, row.getWidth() * 27 / 100)));
    row.removeFromLeft (6);
    helpBox.setBounds (row.removeFromLeft (juce::jmin (178, row.getWidth() * 40 / 100)));
    row.removeFromLeft (8);
    octaveToggle.setBounds (row.removeFromLeft (juce::jmin (122, row.getWidth() / 2)));
    row.removeFromLeft (4);
    tempoSlider.setBounds (row.removeFromLeft (juce::jmin (240, row.getWidth())));

    area.removeFromTop (6);
    piano.setBounds (area.removeFromBottom (juce::jlimit (56, 110, area.getHeight() / 5)));
    area.removeFromBottom (4);
    auto session = area.removeFromBottom (22);
    resetButton.setBounds (session.removeFromRight (110));
    session.removeFromRight (8);
    sessionArea = session;
    area.removeFromBottom (4);

    scoreArea = area;
    auto inside = scoreArea.reduced (12, 6);
    headerArea = inside.removeFromTop (juce::jlimit (34, 50, inside.getHeight() / 5));
    feedbackArea = inside.removeFromBottom (24);
    scoreView.setBounds (inside);
}

void SightReadingWidget::mouseDown (const juce::MouseEvent&) { grabKeyboardFocus(); }

bool SightReadingWidget::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey)
    {
        startButton.onClick();
        return true;
    }
    if (key == juce::KeyPress::returnKey)
    {
        newScore();
        return true;
    }
    return false;
}

void SightReadingWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (menuArea.toFloat(), 6.0f);
    g.fillRoundedRectangle (scoreArea.toFloat(), 6.0f);

    g.setColour (colours::textDim);
    g.setFont (font (12.0f, true));
    for (const auto& [text, area] : captions)
        g.drawText (text, area, juce::Justification::centredLeft);

    auto header = headerArea;
    g.setColour (colours::text);
    g.setFont (font (15.0f, true));
    g.drawFittedText (headline(), header.removeFromTop (19), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (colours::textDim);
    g.setFont (font (12.0f));
    g.drawFittedText (utf8 (reading::levelDescription (exercise, level)), header, juce::Justification::topLeft, 2, 0.8f);

    g.setColour (feedbackColour);
    g.setFont (font (14.5f, true));
    g.drawFittedText (feedback, feedbackArea, juce::Justification::centredLeft, 1, 0.7f);

    g.setColour (colours::textDim);
    g.setFont (font (12.5f));
    g.drawFittedText (sessionText(), sessionArea, juce::Justification::centredLeft, 1, 0.7f);
}

} // namespace mbox
